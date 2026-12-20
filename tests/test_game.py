"""Kiểm tra ván thật bằng WebSocket, kể cả dữ liệu riêng từng người."""

import os
from collections import Counter
from contextlib import ExitStack

from test_auth import call, client, server
from test_room import command, credentials, event, silent, state


def read_views(members, ids, game_id, phase, phase_id, seconds, offline=None):
    views = {}
    for i, sock in enumerate(members):
        if i == offline:
            continue
        data = event(sock, "game.state")
        assert data["gameId"] == game_id and data["hostId"] == ids[0]
        assert data["hostOnline"] == (offline != 0)
        assert data["phase"] == phase and data["phaseId"] == phase_id
        assert data["round"] == (2 if phase_id == 7 else 1)
        assert 0 < data["remainingMs"] <= data["durationMs"] == seconds * 1000
        assert data["players"] == [
            {"id": ids[j], "name": f"Player_{j}", "seat": j, "alive": True, "online": j != offline}
            for j in range(1, len(members))
        ]
        if phase not in ("NIGHT", "WITCH"):
            assert data.pop("deaths") == []
        if phase == "RESOLVE":
            assert data.pop("voteResult") == {"status": "NO_VOTES", "counts": [], "required": 3}
        if phase == "VOTE":
            assert data.pop("ballot") == {"round": 1, "required": 3, "targets": [0]*7 + [-1]*3}
        if phase == "DISCUSS":
            assert data.pop("skip") == {"required": 6, "seats": []}
        if phase_id >= 6:
            assert data.pop("voteHistory")[0]["status"] == "NO_VOTES"
        assert data.pop("settings")["revealOnDeath"]
        assert set(data) == {"code", "gameId", "hostId", "hostName", "hostOnline", "capacity",
                             "phase", "phaseId", "round", "durationMs", "remainingMs", "players", "self"}
        views[i] = data["self"]
        assert views[i]["id"] == ids[i]
    return views


def check_roles(views, ids, phase="NIGHT"):
    assert views[0] == {"id": ids[0], "actions": []}
    roles = Counter(views[i]["role"] for i in range(1, len(views)))
    assert roles == {"WEREWOLF": 2, "SEER": 1, "WITCH": 1, "GUARD": 1, "VILLAGER": 2}
    wolves = [i for i in views if views[i].get("role") == "WEREWOLF"]
    for i in range(1, len(views)):
        role = views[i]["role"]
        expected = {"id": ids[i], "actions": [], "role": role}
        if phase == "VOTE":
            expected["actions"] = ["VOTE"]
        if phase == "NIGHT" and role in ("WEREWOLF", "SEER", "GUARD"):
            expected["actions"] = [{"WEREWOLF": "WOLF_PICK", "SEER": "SEER_CHECK", "GUARD": "GUARD"}[role]]
        if role == "SEER":
            expected["checks"] = []
        if role == "WITCH":
            expected.update(healLeft=True, poisonLeft=True)
            if phase == "WITCH":
                expected["actions"] = ["POISON"]
        if i in wolves:
            expected["wolfIds"] = [ids[j] for j in wolves if j != i]
            if phase == "NIGHT":
                expected["wolfPicks"] = [dict(id=ids[j], targetId=0) for j in wolves]
        assert views[i] == expected


def main():
    os.environ["MASOI_FAST"] = "1"
    with server(":memory:") as address, ExitStack() as stack:
        sockets = [stack.enter_context(client(address)) for _ in range(9)]
        host, player, outsider = sockets[0], sockets[1], sockets[-1]
        members = sockets[:-1]
        for name in ("game.start", "game.stop", "state.get"):
            command(host, name, error="NOT_AUTHENTICATED")
        ids = []
        for i, sock in enumerate(sockets):
            sock.settimeout(9)
            call(sock, "register", credentials(i))
            ids.append(call(sock, "login", credentials(i))["userId"])

        code = command(host, "room.create")["code"]
        state([host], code, [])
        for seat, sock in enumerate(members[1:], 1):
            command(sock, "room.join", {"code": code})
            state(members[:seat + 1], code, list(range(1, seat + 1)))
            if seat == 4:
                command(host, "game.start", error="NOT_ENOUGH_PLAYERS")
        command(player, "game.start", error="FORBIDDEN")
        command(host, "game.start", {"role": "SEER"}, "INVALID_COMMAND")
        command(host, "state.get", error="NO_GAME")
        assert command(outsider, "room.list")["rooms"][0]["code"] == code
        print("PASS: authentication, minimum player count and host-only start")

        game_id = command(host, "game.start")["gameId"]
        assert event(outsider, "lobby.state")["rooms"] == []
        views = read_views(members, ids, game_id, "NIGHT", 1, 5)
        check_roles(views, ids)
        command(player, "state.get")
        assert event(player, "game.state")["self"] == views[1]
        silent(host, outsider, *members[2:])
        print("PASS: private roles, wolf allies, host view and targeted state refresh")

        command(outsider, "room.join", {"code": code}, "GAME_IN_PROGRESS")
        command(outsider, "state.get", error="NOT_IN_ROOM")
        command(host, "game.start", error="GAME_IN_PROGRESS")
        command(host, "room.kick", {"targetId": ids[1]}, "GAME_IN_PROGRESS")
        command(host, "room.invite", {"username": "Player_8"}, "GAME_IN_PROGRESS")
        command(player, "room.leave", error="GAME_IN_PROGRESS")
        command(player, "game.stop", error="FORBIDDEN")
        villager = next(members[i] for i in views if views[i].get("role") == "VILLAGER")
        command(villager, "chat.send", {"text": "Đêm"}, "CHAT_CLOSED")
        print("PASS: hidden room, locked roster and night chat")

        for i in (2, 0):
            members[i].close()
            partial = read_views(members, ids, game_id, "NIGHT", 1, 5, offline=i)
            assert partial == {k: v for k, v in views.items() if k != i}
            members[i] = stack.enter_context(client(address))
            members[i].settimeout(9)
            assert call(members[i], "login", credentials(i))["inGame"]
            assert read_views(members, ids, game_id, "NIGHT", 1, 5) == views
        host = members[0]
        print("PASS: player and host reconnect without changing seats or roles")

        phases = [("WITCH", 2), ("DAWN", 1), ("DISCUSS", 6), ("VOTE", 3), ("RESOLVE", 1), ("NIGHT", 5)]
        for phase_id, (phase, seconds) in enumerate(phases, 2):
            updated = read_views(members, ids, game_id, phase, phase_id, seconds)
            check_roles(updated, ids, phase)
            assert all(updated[i].get("role") == views[i].get("role") for i in views)
            if phase == "DISCUSS":
                command(host, "chat.send", {"text": "Quản trò"}, "CHAT_CLOSED")
                command(player, "chat.send", {"text": "Chào làng!"})
                for sock in members:
                    assert event(sock, "chat.message")["senderId"] == ids[1]
            if phase == "VOTE":
                command(player, "chat.send", {"text": "Chờ mình giải thích"})
                for sock in members:
                    assert event(sock, "chat.message")["senderId"] == ids[1]
        silent(outsider)
        print("PASS: automatic phase cycle, discussion permissions and round two")

        command(host, "game.stop")
        state(members, code, list(range(1, 8)))
        assert event(outsider, "lobby.state")["rooms"][0]["count"] == 7
        command(player, "state.get", error="NO_GAME")
        next_id = command(host, "game.start")["gameId"]
        assert next_id != game_id
        check_roles(read_views(members, ids, next_id, "NIGHT", 1, 5), ids)
        print("PASS: stop, lobby restore and new game")


if __name__ == "__main__":
    main()
