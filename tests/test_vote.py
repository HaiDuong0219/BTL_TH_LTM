"""Hai phòng bỏ phiếu trên cùng server, dùng tài khoản và WebSocket riêng."""

import os
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack

from test_auth import call, client, server
from test_room import command, credentials, event, silent, state


class Table:
    def __init__(self, address, stack, offset):
        self.address = address
        self.stack = stack
        self.offset = offset
        self.sockets = []
        self.ids = []
        for i in range(6):
            sock = self.connect()
            self.sockets.append(sock)
            if not i:
                command(sock, "game.vote", error="NOT_AUTHENTICATED")
            account = credentials(offset + i)
            call(sock, "register", account)
            self.ids.append(call(sock, "login", account)["userId"])
        self.host = self.sockets[0]
        self.reveal = not offset
        self.code = command(self.host, "room.create")["code"]
        state([self.host], self.code, [])
        command(self.host, "game.vote", error="NO_GAME")
        for i, sock in enumerate(self.sockets[1:], 1):
            command(sock, "room.join", {"code": self.code})
            state(self.sockets[:i + 1], self.code, list(range(1, i + 1)))
        settings = dict(revealOnDeath=self.reveal, night=5, witch=2, discuss=6, vote=3)
        settings.update(deadChat=offset != 20, allowSkip=offset != 20)
        command(self.sockets[1], "room.settings", settings, "FORBIDDEN")
        command(self.host, "room.settings", dict(settings, night=0), "INVALID_SETTINGS")
        command(self.host, "room.settings", dict(settings, revealOnDeath=1), "INVALID_COMMAND")
        command(self.host, "room.settings", dict(settings, allowSkip=1), "INVALID_COMMAND")
        command(self.host, "room.settings", dict(settings, deadChat="false"), "INVALID_COMMAND")
        command(self.host, "room.settings", settings)
        for sock in self.sockets:
            assert event(sock, "room.state")["settings"] == dict(settings, fast=True)
        self.game_id = command(self.host, "game.start")["gameId"]
        first = self.phase("NIGHT")
        command(self.host, "room.settings", settings, "GAME_IN_PROGRESS")
        self.roles = {self.ids[i]: first[i]["self"]["role"] for i in range(1, 6)}
        self.wolf = next(i for i in range(1, 6) if self.roles[self.ids[i]] == "WEREWOLF")
        self.village = [i for i in range(1, 6) if i != self.wolf]

    def connect(self):
        sock = self.stack.enter_context(client(self.address))
        sock.settimeout(10)
        return sock

    def phase(self, name):
        final = name == "FINISHED"
        states = {}
        for i, sock in enumerate(self.sockets):
            if not sock:
                continue
            data = event(sock, "game.result" if final else "game.state")
            assert data["code"] == self.code and data["gameId"] == self.game_id
            assert data["phase"] == name and data["self"]["id"] == self.ids[i]
            assert ("winner" in data) == final
            assert ("voteResult" in data) == (name == "RESOLVE" or (final and data["winner"] == "VILLAGE"))
            assert data["settings"]["revealOnDeath"] == self.reveal
            assert all(("role" in p) == (final or (self.reveal and not p["alive"])) for p in data["players"])
            if final:
                assert {p["id"]: p["role"] for p in data["players"]} == self.roles
                assert set(data["self"]) == {"id", "actions"}
            if states:
                other = next(iter(states.values()))
                assert other["players"] == data["players"]
                assert other.get("voteResult") == data.get("voteResult")
            states[i] = data
        self.turn = {"gameId": self.game_id, "phaseId": data["phaseId"]}
        return states

    def vote(self, who, target, error=None):
        target_id = self.ids[target] if target is not None else 0
        sock = self.sockets[who]
        reply = command(sock, "game.vote", dict(self.turn, targetId=target_id), error)
        if not error:
            assert reply == {"accepted": True}
            updates = [event(s, "game.votes") for s in self.sockets if s]
            assert all(data == updates[0] for data in updates)
            snapshot = updates[0]["ballot"]
            assert updates[0] == dict(self.turn, ballot=snapshot)
            assert snapshot["targets"][who - 1] == (target or 0)
            assert snapshot["required"] == 2

    def bite(self, target):
        sock = self.sockets[self.wolf]
        command(sock, "game.action", dict(self.turn, action="WOLF_PICK", targetId=self.ids[target]))
        event(sock, "game.state")


def village_game(address):
    with ExitStack() as stack:
        t = Table(address, stack, 0)
        a, b, c, d = t.village
        t.vote(a, b, "FORBIDDEN")
        for phase in ("WITCH", "DAWN", "DISCUSS", "VOTE"):
            t.phase(phase)
        payload = dict(t.turn, targetId=t.ids[b])
        command(t.sockets[a], "game.vote", dict(payload, voterId=t.ids[d]), "INVALID_COMMAND")
        command(t.sockets[a], "game.vote", dict(payload, phaseId=4), "STALE_PHASE")
        command(t.sockets[a], "game.vote", dict(payload, gameId="old"), "STALE_PHASE")
        t.vote(0, a, "FORBIDDEN")
        t.vote(a, a, "INVALID_TARGET")
        t.vote(a, 0, "INVALID_TARGET")
        t.vote(a, b)
        t.vote(a, c)
        t.vote(a, None)
        t.vote(a, b)
        t.vote(c, d)
        silent(*t.sockets)
        print("PASS: authentication, spoofed fields, stale votes, public changes and withdrawal")

        t.sockets[a].close()
        t.sockets[a] = None
        updates = t.phase("VOTE")
        assert all("choice" not in s["self"] for i, s in updates.items() if i != c)
        t.sockets[a] = t.connect()
        assert call(t.sockets[a], "login", credentials(t.offset + a))["inGame"]
        assert t.phase("VOTE")[a]["self"]["choice"]["targetId"] == t.ids[b]
        summary = t.phase("RESOLVE")[0]
        assert summary["voteHistory"][0]["targets"][a-1] == b
        assert summary["voteResult"] == {"status": "TIE", "required": 2, "counts": [
            {"id": t.ids[b], "votes": 1}, {"id": t.ids[d], "votes": 1}]}
        assert all(p["alive"] for p in summary["players"])
        command(t.sockets[a], "game.vote", payload, "STALE_PHASE")
        print("PASS: reconnect preserves one vote, tied leaders survive and late votes fail")

        for phase in ("NIGHT", "WITCH", "DAWN", "DISCUSS", "VOTE"):
            states = t.phase(phase)
            assert all("choice" not in s["self"] for s in states.values())
        t.vote(a, t.wolf)
        t.vote(b, t.wolf)
        result = t.phase("RESOLVE")[0]
        assert result["deaths"] == []
        assert len(result["voteHistory"]) == 2
        assert result["voteResult"] == {"status": "ELIMINATED", "required": 2, "eliminatedId": t.ids[t.wolf],
                                        "counts": [{"id": t.ids[t.wolf], "votes": 2}]}
        final = t.phase("FINISHED")
        assert all(s["winner"] == "VILLAGE" and s["round"] == 2 for s in final.values())
        command(t.host, "game.stop", error="GAME_OVER")
        command(t.host, "state.get")
        assert event(t.host, "game.result")["winner"] == "VILLAGE"
        t.vote(a, b, "FORBIDDEN")
        print("PASS: final wolf eliminated, result only after tally, resync and locked finish")

        state(t.sockets, t.code, [1, 2, 3, 4, 5])
        command(t.host, "state.get", error="NO_GAME")
        old_id = t.game_id
        t.game_id = command(t.host, "game.start")["gameId"]
        assert old_id != t.game_id
        fresh = t.phase("NIGHT")[0]
        assert "voteHistory" not in fresh
        assert fresh["round"] == 1 and all(p["alive"] for p in fresh["players"])
        print("PASS: room restored automatically, next game has new ID and clean seats")


def wolves_game(address):
    with ExitStack() as stack:
        t = Table(address, stack, 20)
        a, b, c, d = t.village
        t.bite(a)
        for phase in ("WITCH", "DAWN", "DISCUSS", "VOTE"):
            states = t.phase(phase)
            if phase == "DISCUSS" and t.offset == 20:
                assert "skip" not in states[b] and not states[b]["settings"]["deadChat"]
                command(t.sockets[b], "game.skip", dict(t.turn, agree=True), "FORBIDDEN")
                command(t.sockets[a], "chat.dead", dict(t.turn, text="test"), "CHAT_CLOSED")
                print("PASS: per-room settings disable dead chat and discussion skipping")
        assert not states[a]["self"]["actions"]
        command(t.sockets[a], "chat.send", {"text": "test"}, "CHAT_CLOSED")
        command(t.host, "chat.send", {"text": "test"}, "CHAT_CLOSED")
        t.vote(a, b, "FORBIDDEN")
        t.vote(c, a, "INVALID_TARGET")
        t.vote(c, b)
        t.vote(d, b)
        summary = t.phase("RESOLVE")[0]
        assert summary["deaths"] == [t.ids[a]]
        assert summary["voteResult"]["eliminatedId"] == t.ids[b]
        assert [p["id"] for p in summary["players"] if not p["alive"]] == [t.ids[a], t.ids[b]]
        print("PASS: night deaths distinct from day elimination, dead players cannot vote")

        t.phase("NIGHT")
        t.bite(c)
        t.phase("WITCH")
        dawn = t.phase("DAWN")[0]
        assert dawn["deaths"] == [t.ids[c]]
        assert t.phase("FINISHED")[0]["winner"] == "WOLVES"
        t.host.close()
        t.sockets[0] = None
        final = t.phase("FINISHED")
        assert all(not s["hostOnline"] for s in final.values())
        for sock in t.sockets[1:]:
            assert event(sock, "room.closed")["code"] == t.code
        command(t.sockets[d], "room.join", {"code": t.code}, "ROOM_NOT_FOUND")
        print("PASS: independent room, wolf parity at dawn and automatic closure without host")


def insufficient_game(address):
    with ExitStack() as stack:
        t = Table(address, stack, 40)
        for phase in ("WITCH", "DAWN", "DISCUSS", "VOTE"):
            t.phase(phase)
        t.vote(1, 2)
        command(t.host, "state.get")
        assert event(t.host, "game.state")["ballot"]["targets"][0] == 2
        result = t.phase("RESOLVE")[0]
        assert result["voteResult"] == {"status": "INSUFFICIENT", "required": 2,
                                        "counts": [{"id": t.ids[2], "votes": 1}]}
        assert all(p["alive"] for p in result["players"])
        assert t.phase("NIGHT")[0]["voteHistory"] == result["voteHistory"]
        command(t.host, "game.stop")
        state(t.sockets, t.code, [1, 2, 3, 4, 5])
        print("PASS: single leader below threshold survives and ballot stays in history")


def settings_test():
    os.environ["MASOI_FAST"] = "0"
    with server(":memory:") as address, ExitStack() as stack:
        members = [stack.enter_context(client(address)) for _ in range(7)]
        for i, sock in enumerate(members):
            call(sock, "register", credentials(i))
            call(sock, "login", credentials(i))
        host, other, *players = members
        code = command(host, "room.create")["code"]
        defaults = dict(night=30, witch=12, discuss=60, vote=30, revealOnDeath=True, fast=False)
        defaults.update(deadChat=True, allowSkip=True)
        assert event(host, "room.state")["settings"] == defaults
        rules = dict(night=45, witch=15, discuss=120, vote=60, revealOnDeath=False)
        for key, value in (("vote", 3), ("night", 5), ("witch", 0), ("discuss", 2**32 + 60)):
            command(host, "room.settings", {**rules, key: value}, "INVALID_SETTINGS")
        command(host, "room.settings", dict(rules, fast=True), "INVALID_COMMAND")
        command(host, "room.settings", rules)
        expected = dict(rules, fast=False, deadChat=True, allowSkip=True)
        assert event(host, "room.state")["settings"] == expected
        command(other, "room.create")
        assert event(other, "room.state")["settings"] == defaults
        group = [host]
        for p in players:
            command(p, "room.join", {"code": code})
            group.append(p)
            for s in group:
                assert event(s, "room.state")["settings"] == expected
        command(host, "game.start")
        for s in group:
            view = event(s, "game.state")
            assert view["settings"] == expected and view["durationMs"] == 45000
        command(host, "game.stop")
        for s in group:
            assert event(s, "room.state")["settings"] == expected
    print("PASS: normal room settings, validation, isolation, late join and retention after stop")


if __name__ == "__main__":
    settings_test()
    os.environ["MASOI_FAST"] = "1"
    with server(":memory:") as address, ThreadPoolExecutor(3) as pool:
        jobs = [pool.submit(run, address) for run in (village_game, wolves_game, insufficient_game)]
        for job in jobs:
            job.result()
