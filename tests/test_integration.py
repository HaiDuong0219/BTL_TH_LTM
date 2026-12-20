"""Hai phòng đầy, rớt TCP giữa ván và khôi phục bằng vé một lần."""

import os
import socket
import struct
from contextlib import ExitStack

from test_auth import call, client, server
from test_room import command, credentials, event, silent, state


class FullRoom:
    def __init__(self, address, stack, offset):
        self.address = address
        self.stack = stack
        self.members = {}
        self.ids = []
        self.roles = {}
        for seat in range(11):
            sock = self.connect()
            self.members[seat] = sock
            account = credentials(offset + seat)
            call(sock, "register", account)
            self.ids.append(call(sock, "login", account)["userId"])
        self.code = command(self.members[0], "room.create")["code"]
        state([self.members[0]], self.code, [])
        for seat in range(1, 11):
            command(self.members[seat], "room.join", {"code": self.code})
            state([self.members[i] for i in range(seat + 1)], self.code, list(range(1, seat + 1)))

    def connect(self):
        sock = self.stack.enter_context(client(self.address))
        sock.settimeout(8)
        return sock

    def start(self):
        self.game = command(self.members[0], "game.start")["gameId"]
        self.views()
        assert list(self.roles.values()).count("WEREWOLF") == 2

    def check(self, data, seat):
        assert data["gameId"] == self.game and data["code"] == self.code
        assert data["phase"] == "NIGHT" and data["phaseId"] == 1
        assert data["hostOnline"] == (0 in self.members)
        assert data["self"]["id"] == self.ids[seat]
        assert ("role" in data["self"]) == bool(seat)
        role = data["self"].get("role")
        assert self.roles.setdefault(seat, role) == role
        assert "ticket" not in str(data)
        assert len(data["players"]) == 10
        for i, p in enumerate(data["players"], 1):
            assert p["seat"] == i and p["id"] == self.ids[i]
            assert p["online"] == (i in self.members) and "role" not in p

    def views(self):
        for seat, sock in self.members.items():
            self.check(event(sock, "game.state"), seat)

    def ticket(self, seat):
        result = call(self.members[seat], "ticket", {"gameId": self.game})
        assert len(result["ticket"]) == 64
        return {"gameId": self.game, "ticket": result["ticket"]}

    def drop(self, seat):
        sock = self.members.pop(seat)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
        sock.close()
        self.views()

    def restore(self, seat, data):
        sock = self.connect()
        result = call(sock, "resume", data)
        assert result["inGame"] and result["userId"] == self.ids[seat]
        self.members[seat] = sock
        self.views()


def main():
    os.environ["MASOI_FAST"] = "0"
    with server(":memory:") as address, ExitStack() as stack:
        a = FullRoom(address, stack, 0)
        b = FullRoom(address, stack, 11)
        outsider = a.connect()
        call(outsider, "ticket", {}, "NOT_AUTHENTICATED")
        call(a.members[0], "ticket", {"gameId": "old"}, "NO_GAME")
        for table in (a, b):
            command(table.members[1], "chat.send", {"text": table.code})
            for sock in table.members.values():
                assert event(sock, "chat.message")["text"] == table.code
        a.start()
        b.start()
        assert a.game != b.game and a.code != b.code
        print("PASS: 22 members in two full rooms, isolated chat and private roles")

        guard = next(i for i in a.roles if a.roles[i] == "GUARD")
        action = {"gameId": a.game, "phaseId": 1, "action": "GUARD", "targetId": a.ids[guard]}
        command(a.members[guard], "game.action", action)
        assert event(a.members[guard], "game.state")["self"]["choice"]["targetId"] == a.ids[guard]
        old, ticket = a.ticket(guard), a.ticket(guard)
        call(outsider, "resume", old, "RESUME_EXPIRED")
        call(outsider, "resume", ticket, "SESSION_ACTIVE")
        a.drop(guard)
        call(outsider, "resume", dict(ticket, gameId=b.game), "RESUME_EXPIRED")
        call(outsider, "resume", dict(ticket, userId=1), "INVALID_COMMAND")
        a.restore(guard, ticket)
        call(outsider, "resume", ticket, "RESUME_EXPIRED")
        command(a.members[guard], "state.get")
        assert event(a.members[guard], "game.state")["self"]["choice"]["targetId"] == a.ids[guard]
        silent(*b.members.values())
        print("PASS: TCP reset, ticket rotation, single use and pending guard action")

        tickets = {i: a.ticket(i) for i in a.members}
        for i in list(a.members):
            a.drop(i)
        command(b.members[0], "state.get")
        b.check(event(b.members[0], "game.state"), 0)
        for i in [1, 0, *range(2, 11)]:
            a.restore(i, tickets[i])
        command(a.members[1], "game.stop", error="FORBIDDEN")
        silent(*b.members.values())
        print("PASS: empty room recovered, host and ten players reclaim original seats")

        revoked = a.ticket(1)
        call(a.members.pop(1), "logout")
        a.views()
        call(outsider, "resume", revoked, "RESUME_EXPIRED")
        a.members[1] = a.connect()
        assert call(a.members[1], "login", credentials(1))["inGame"]
        a.views()
        expired = a.ticket(0)
        command(a.members[0], "game.stop")
        state(a.members.values(), a.code, list(range(1, 11)))
        call(outsider, "resume", expired, "RESUME_EXPIRED")
        command(b.members[0], "state.get")
        b.check(event(b.members[0], "game.state"), 0)
        print("PASS: logout and game stop revoke tickets, password fallback works")


if __name__ == "__main__":
    main()
