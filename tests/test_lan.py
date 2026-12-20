"""Kiểm tra hai listener trên loopback, không thay đổi firewall của máy."""

import os
import subprocess
import sys
from contextlib import ExitStack

from test_auth import call, client, server
from test_room import command, credentials, event, state
from test_ws import connect, handshake, headers, upgrade

LAN_IP = "192.168.50.7"
BIND_IP = "127.0.0.2"


def status(address, request):
    with connect(address) as sock:
        sock.sendall(request)
        return int(headers(sock).split()[1])


def test_config():
    for public, bind in [("0.0.0.0", BIND_IP), ("127.0.0.1", BIND_IP),
                         ("192.168.7.1.invalid", BIND_IP), (LAN_IP, "0.0.0.0"),
                         (LAN_IP, "127.0.0.1"), ("203.0.113.1", BIND_IP)]:
        result = subprocess.run([sys.argv[1], "--lan", public, bind, "0"],
                                env=dict(os.environ, MASOI_DB=":memory:"),
                                capture_output=True, timeout=5)
        assert result.returncode == 1 and b"IPv4" in result.stderr
    with server(":memory:") as local:
        assert status(local, handshake(local, LAN_IP)) == 403
    print("PASS: local default and explicit private LAN configuration")


def test_headers(local, lan):
    authority = f"{LAN_IP}:{lan[1]}"
    assert status(lan, f"GET / HTTP/1.1\r\nHost: {authority}\r\n\r\n".encode()) == 200
    assert status(local, handshake(local, LAN_IP)) == 403
    for host in ("localhost", "127.0.0.1", BIND_IP, LAN_IP + ".example", "192.168.50.8"):
        assert status(lan, handshake(lan, host)) == 403
    request = handshake(lan, LAN_IP)
    origin = f"Origin: http://{authority}\r\n".encode()
    for changed in (b"", b"Origin: null\r\n", b"Origin: http://localhost\r\n",
                    origin.replace(b"http:", b"https:"), origin.replace(authority.encode(), (authority + "0").encode())):
        assert status(lan, request.replace(origin, changed)) == 403
    assert status(lan, request.replace(authority.encode(), (authority + "0").encode())) == 403
    assert status(lan, request.replace(origin, origin + origin)) == 400
    print("PASS: LAN HTTP host, port and same-origin WebSocket enforcement")


def test_room(local, lan):
    with ExitStack() as stack:
        host = stack.enter_context(client(local))
        members = [host]
        for _ in range(5):
            sock = stack.enter_context(connect(lan))
            upgrade(sock, lan, host_name=LAN_IP)
            members.append(sock)
        for i, sock in enumerate(members):
            call(sock, "register", credentials(i))
            call(sock, "login", credentials(i))
        code = command(host, "room.create")["code"]
        state([host], code, [])
        for i, sock in enumerate(members[1:], 1):
            command(sock, "room.join", {"code": code})
            state(members[:i + 1], code, list(range(1, i + 1)))
        command(members[1], "chat.send", {"text": "Chào từ LAN"})
        for sock in members:
            assert event(sock, "chat.message")["text"] == "Chào từ LAN"
        game = command(host, "game.start")["gameId"]
        for i, sock in enumerate(members):
            data = event(sock, "game.state")
            assert data["gameId"] == game and data["code"] == code
            assert ("role" in data["self"]) == (i != 0)
            assert all("role" not in p for p in data["players"])
        print("PASS: localhost host and five LAN players share chat, game and private roles")


if __name__ == "__main__":
    test_config()
    with server(":memory:", lan=(LAN_IP, BIND_IP)) as local:
        lan = (BIND_IP, local[1])
        test_headers(local, lan)
        test_room(local, lan)
