"""Hai vòng đêm qua WebSocket, kiểm tra cả dữ liệu không được phép tiết lộ."""

import os
from contextlib import ExitStack

from test_auth import call, client, server
from test_room import command, credentials, event, silent, state


def views(sockets, phase, phase_id):
    states = [event(s, "game.state") for s in sockets]
    public = {k: v for k, v in states[0].items() if k not in ("self", "remainingMs")}
    for data in states:
        assert data["phase"] == phase and data["phaseId"] == phase_id
        assert {k: v for k, v in data.items() if k not in ("self", "remainingMs")} == public
        for p in data["players"]:
            expected = {"seat", "id", "name", "alive", "online"}
            if not p["alive"]:
                expected.update(("role", "deathRound"))
                assert 1 <= p["deathRound"] <= data["round"]
            assert set(p) == expected
        me = data["self"]
        alive = any(p["id"] == me["id"] and p["alive"] for p in data["players"])
        assert ("wolfPicks" in me) == (alive and phase == "NIGHT" and me.get("role") == "WEREWOLF")
        if me.get("role") != "SEER":
            assert "checks" not in me
        if me.get("role") != "WITCH":
            assert not {"victimId", "healLeft", "poisonLeft"}.intersection(me)
        if me.get("role") != "GUARD":
            assert "lastGuardId" not in me
        if me.get("role") != "WEREWOLF":
            assert "wolfIds" not in me
    assert states[0]["self"] == {"id": public["hostId"], "actions": []}
    assert not {"checks", "victimId", "lastGuardId", "choice", "wolfIds"}.intersection(public)
    return states


def main():
    os.environ["MASOI_FAST"] = "1"
    with server(":memory:") as address, ExitStack() as stack:
        sockets = [stack.enter_context(client(address)) for _ in range(8)]
        host = sockets[0]
        command(host, "game.action", error="NOT_AUTHENTICATED")
        ids = []
        for i, sock in enumerate(sockets):
            sock.settimeout(10)
            call(sock, "register", credentials(i))
            ids.append(call(sock, "login", credentials(i))["userId"])
        code = command(host, "room.create")["code"]
        state([host], code, [])
        command(host, "game.action", error="NO_GAME")
        for i in range(1, 8):
            command(sockets[i], "room.join", {"code": code})
            state(sockets[:i + 1], code, list(range(1, i + 1)))
        game_id = command(host, "game.start")["gameId"]
        states = views(sockets, "NIGHT", 1)
        by_role = {}
        for i, data in enumerate(states[1:], 1):
            by_role.setdefault(data["self"]["role"], []).append(i)
        w1, w2 = by_role["WEREWOLF"]
        seer, guard, witch, villager = [by_role[r][0] for r in ("SEER", "GUARD", "WITCH", "VILLAGER")]

        def act(i, phase, name, target, error=None):
            payload = dict(gameId=game_id, phaseId=phase, action=name, targetId=ids[target] if target else 0)
            result = command(sockets[i], "game.action", payload, error)
            if not error:
                assert result == {"accepted": True}
                private = event(sockets[i], "game.state")["self"]
                if i in (w1, w2) and phase == 1:
                    peer = w1 if i == w2 else w2
                    pack = event(sockets[peer], "game.state")["self"]["wolfPicks"]
                    assert private["wolfPicks"] == pack
                    assert {p["id"]: p["targetId"] for p in pack}[ids[i]] == (ids[target] if target else 0)
                if name == "CANCEL":
                    assert "choice" not in private
                else:
                    assert private["choice"] == {"action": name, "targetId": ids[target]}

        base = dict(gameId=game_id, phaseId=1, action="WOLF_PICK", targetId=ids[witch])
        command(sockets[w1], "game.action", dict(base, actorId=ids[w2]), "INVALID_COMMAND")
        command(sockets[w1], "game.action", dict(base, gameId="old"), "STALE_PHASE")
        act(0, 1, "WOLF_PICK", witch, "FORBIDDEN")
        act(villager, 1, "SEER_CHECK", witch, "FORBIDDEN")
        act(w1, 1, "WOLF_PICK", w2, "INVALID_TARGET")
        act(witch, 1, "POISON", w2, "FORBIDDEN")
        act(w1, 1, "WOLF_PICK", witch)
        act(w2, 1, "WOLF_PICK", guard)
        act(w2, 1, "CANCEL", None)
        act(w2, 1, "WOLF_PICK", witch)
        print("PASS: living wolf teammates see picks, changes and cancellation")
        act(guard, 1, "GUARD", guard)
        act(seer, 1, "SEER_CHECK", w1)
        silent(*sockets)
        print("PASS: server-bound actors, stale game, hidden choices and invalid actions")

        secret = dict(text="Chọn cùng mục tiêu 🐺", gameId=game_id, phaseId=1)
        command(sockets[seer], "chat.send", secret, "CHAT_CLOSED")
        command(sockets[w1], "chat.send", dict(secret, channel="public"), "INVALID_COMMAND")
        command(sockets[w1], "chat.send", secret)
        for i in (w1, w2):
            message = event(sockets[i], "chat.message")
            assert message["channel"] == "WOLVES" and message["text"] == secret["text"]
            assert message["senderId"] == ids[w1]
        silent(*sockets)
        print("PASS: wolf chat only reaches living pack members")

        sockets[seer].close()
        for i, sock in enumerate(sockets):
            if i != seer:
                assert "choice" not in event(sock, "game.state")["self"] or i in (w1, w2, guard)
        sockets[seer] = stack.enter_context(client(address))
        sockets[seer].settimeout(10)
        assert call(sockets[seer], "login", credentials(seer))["inGame"]
        states = views(sockets, "NIGHT", 1)
        assert states[seer]["self"]["choice"] == {"action": "SEER_CHECK", "targetId": ids[w1]}
        assert not states[seer]["self"]["checks"]
        print("PASS: pending action survives disconnect and authenticated rejoin")

        states = views(sockets, "WITCH", 2)
        assert states[seer]["self"]["checks"] == [{"round": 1, "targetId": ids[w1], "role": "WEREWOLF"}]
        assert states[witch]["self"]["victimId"] == ids[witch]
        assert states[witch]["self"]["actions"] == ["HEAL", "POISON"]
        assert states[guard]["self"]["lastGuardId"] == ids[guard]
        assert all("choice" not in s["self"] for s in states)
        act(w2, 1, "WOLF_PICK", guard, "STALE_PHASE")
        act(witch, 2, "HEAL", witch)
        act(witch, 2, "CANCEL", None)
        act(witch, 2, "POISON", w1)
        states = views(sockets, "DAWN", 3)
        dead = sorted([ids[w1], ids[witch]])
        assert states[0]["deaths"] == dead
        assert {p["role"] for p in states[0]["players"] if not p["alive"]} == {"WEREWOLF", "WITCH"}
        assert [p["id"] for p in states[0]["players"] if not p["alive"]] == dead
        assert states[witch]["self"]["healLeft"] and not states[witch]["self"]["poisonLeft"]
        assert "victimId" not in states[witch]["self"]
        print("PASS: filtered seer and witch data, potion choice and simultaneous dawn deaths")

        discussion = views(sockets, "DISCUSS", 4)
        assert discussion[0]["skip"] == {"required": 4, "seats": []}
        ghost = dict(text="Chào người đã chết", gameId=game_id, phaseId=4)
        for i in (0, w2, seer):
            command(sockets[i], "chat.dead", ghost, "CHAT_CLOSED")
        command(sockets[w1], "chat.dead", dict(ghost, phaseId=3), "STALE_PHASE")
        command(sockets[w1], "chat.dead", dict(ghost, channel="WOLVES"), "INVALID_COMMAND")
        command(sockets[w1], "chat.dead", ghost)
        for i in (witch, w1):
            msg = event(sockets[i], "chat.message")
            assert msg["channel"] == "DEAD" and msg["text"] == ghost["text"]
        silent(*sockets)
        print("PASS: dead chat isolated from living players, pack and host")
        command(sockets[w2], "chat.send", secret, "STALE_PHASE")
        command(sockets[w1], "chat.send", {"text": "Đã chết"}, "CHAT_CLOSED")
        command(sockets[w2], "chat.send", dict(secret, phaseId=4, text="Chào làng"))
        for sock in sockets:
            public = event(sock, "chat.message")
            assert public["text"] == "Chào làng" and "channel" not in public
        skip = dict(gameId=game_id, phaseId=4, agree=True)
        for i in (0, w1, witch):
            command(sockets[i], "game.skip", skip, "FORBIDDEN")
        command(sockets[w2], "game.skip", dict(skip, agree=1), "INVALID_COMMAND")
        voters = [w2, seer, guard, villager]
        previous = 0
        for count in (1, 1, 0, 1, 2, 3):
            command(sockets[voters[max(0, count - 1)]], "game.skip", dict(skip, agree=count > 0))
            if count == 1 and previous == 1:
                silent(*sockets)
                continue
            previous = count
            for sock in sockets:
                assert event(sock, "game.skips")["skip"] == dict(required=4, seats=sorted(voters[:count]))
        command(sockets[seer], "state.get")
        assert event(sockets[seer], "game.state")["skip"]["seats"] == sorted(voters[:3])
        command(sockets[villager], "game.skip", skip)
        vote = views(sockets, "VOTE", 5)[0]
        assert vote["remainingMs"] > 2500 and vote["ballot"]["skipped"]
        assert max(vote["ballot"]["targets"]) == 0
        command(sockets[villager], "game.skip", skip, "STALE_PHASE")
        assert views(sockets, "RESOLVE", 6)[0]["voteHistory"][0]["skipped"]
        print("PASS: skip withdrawal, idempotency, resync, full voting time and public history")
        states = views(sockets, "NIGHT", 7)
        assert all("deaths" not in s for s in states)
        assert states[w1]["self"]["actions"] == []
        act(w1, 7, "WOLF_PICK", seer, "FORBIDDEN")
        act(guard, 7, "GUARD", guard, "INVALID_TARGET")
        act(seer, 7, "SEER_CHECK", w1, "INVALID_TARGET")
        command(sockets[w1], "chat.send", dict(secret, phaseId=7), "CHAT_CLOSED")
        command(sockets[w2], "chat.send", dict(secret, phaseId=7))
        assert event(sockets[w2], "chat.message")["channel"] == "WOLVES"
        silent(*sockets)
        act(w2, 7, "WOLF_PICK", seer)
        silent(*sockets)
        states = views(sockets, "WITCH", 8)
        assert "victimId" not in states[witch]["self"] and not states[witch]["self"]["actions"]
        assert views(sockets, "DAWN", 9)[0]["deaths"] == [ids[seer]]
        print("PASS: stale chat isolation, dead wolves excluded and round two restrictions")

        # Ván mới, hai Sói chia phiếu cho hai Dân Làng. Không ai bảo vệ hay dùng bình.
        command(host, "game.stop")
        state(sockets, code, list(range(1, 8)))
        game_id = command(host, "game.start")["gameId"]
        states = views(sockets, "NIGHT", 1)
        roles = [s["self"].get("role") for s in states]
        w1, w2 = [i for i, role in enumerate(roles) if role == "WEREWOLF"]
        first, second = [i for i, role in enumerate(roles) if role == "VILLAGER"]
        witch = roles.index("WITCH")
        act(w1, 1, "WOLF_PICK", first)
        act(w2, 1, "WOLF_PICK", second)
        states = views(sockets, "WITCH", 2)
        victim = states[witch]["self"]["victimId"]
        assert victim in (ids[first], ids[second])
        command(sockets[witch], "state.get")
        assert event(sockets[witch], "game.state")["self"]["victimId"] == victim
        dawn = views(sockets, "DAWN", 3)[0]
        assert dawn["deaths"] == [victim]
        assert [p["id"] for p in dawn["players"] if not p["alive"]] == [victim]
        print("PASS: tied wolf picks select one victim, stable through resync and dawn")


if __name__ == "__main__":
    main()
