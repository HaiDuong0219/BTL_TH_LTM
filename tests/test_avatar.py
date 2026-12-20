"""Kiểm tra avatar qua WebSocket với cơ sở dữ liệu tạm."""

from contextlib import ExitStack
from pathlib import Path
from tempfile import TemporaryDirectory

from test_auth import call, client, server
from test_room import command, credentials, event


def profiles(path):
    with server(path) as address, client(address) as sock:
        command(sock, "profile.avatar", {"avatar": 3}, "NOT_AUTHENTICATED")
        for i in range(6):
            call(sock, "register", credentials(i))
        assert "avatar" not in call(sock, "login", credentials(0))
        for value in (0, 11, "3", True, 3.5, None):
            command(sock, "profile.avatar", {"avatar": value}, "INVALID_COMMAND")
        command(sock, "profile.avatar", {"avatar": 3, "userId": 2}, "INVALID_COMMAND")
        for value in (1, 10):
            assert command(sock, "profile.avatar", {"avatar": value})["avatar"] == value
        assert call(sock, "me")["avatar"] == 10
        call(sock, "logout")
        assert "avatar" not in call(sock, "login", credentials(1))
        command(sock, "profile.avatar", {"avatar": 8})
        print("PASS: avatar permissions, validation, update and session isolation")


def check_board(sockets, name):
    for index, sock in enumerate(sockets):
        data = event(sock, name)
        assert data["hostAvatar"] == 10
        assert [p.get("avatar") for p in data["players"]] == [8] + [None] * (len(sockets) - 2)
        assert all("role" not in p for p in data["players"])
        if name == "game.state":
            assert ("role" in data["self"]) == (index != 0)


def table(path):
    with server(path) as address, ExitStack() as stack:
        sockets = [stack.enter_context(client(address)) for _ in range(6)]
        host = sockets[0]
        for i, sock in enumerate(sockets):
            assert call(sock, "login", credentials(i)).get("avatar") == {0: 10, 1: 8}.get(i)
        code = command(host, "room.create")["code"]
        assert event(host, "room.state")["hostAvatar"] == 10
        command(host, "profile.avatar", {"avatar": 1}, "ALREADY_IN_ROOM")
        for i, sock in enumerate(sockets[1:], 1):
            command(sock, "room.join", {"code": code})
            check_board(sockets[:i + 1], "room.state")
        print("PASS: stored avatars after restart and consistent waiting room views")
        command(host, "game.start")
        check_board(sockets, "game.state")
        command(sockets[1], "profile.avatar", {"avatar": 2}, "ALREADY_IN_ROOM")
        print("PASS: stable avatars in game and private roles for all six clients")


if __name__ == "__main__":
    with TemporaryDirectory() as folder:
        database = Path(folder) / "users.db"
        profiles(database)
        table(database)
