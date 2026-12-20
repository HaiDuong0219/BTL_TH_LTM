"""HTTPS, WSS và đầu nhận proxy trên loopback. Không mở tunnel ra Internet."""

import json
import ssl
import subprocess
import sys
import tempfile
from contextlib import ExitStack
from pathlib import Path

from check_internet import check
from test_auth import call, client, server
from test_room import command, credentials, event, state
from test_ws import connect, frame, handshake, headers, read_exact, receive, upgrade

HOST = "masoi.example.test"
PROTO = b"X-Forwarded-Proto: https\r\n"


def config():
    for name in ("", "*", "https://game.test", "a.test:443", "a.test/", "x..y",
                 "a-.test", "-x.test", "a" * 64 + ".test", "a.test\r\nHost: b"):
        result = subprocess.run([sys.argv[1], "--tunnel", name, "0"],
                                capture_output=True, timeout=5)
        assert result.returncode == 1 and b"Invalid HOST" in result.stderr
    result = subprocess.run([sys.argv[1], "--tls", HOST, "/dev/null", "/dev/null", "0"],
                            capture_output=True, timeout=5)
    assert result.returncode == 1 and b"Listening" not in result.stdout
    print("PASS: reject malformed hostname and unusable certificate without HTTP fallback")


def secure(address, ctx):
    with connect(address) as raw:
        return ctx.wrap_socket(raw, server_hostname=HOST)


def check_policy(address, ctx=None):
    authority = f"{HOST}:{address[1]}" if ctx else HOST
    request = handshake(address, HOST, tls=True, tunnel=None if ctx else HOST)
    origin = f"Origin: https://{authority}\r\n".encode()
    host = f"Host: {authority}\r\n".encode()
    page = b"GET / HTTP/1.1\r\n" + host + (b"" if ctx else PROTO) + b"\r\n"

    def status(data):
        with secure(address, ctx) if ctx else connect(address) as sock:
            sock.sendall(data)
            response = headers(sock)
            if b" 200 " in response:
                size = int(response.split(b"Content-Length: ")[1].split(b"\r")[0])
                assert read_exact(sock, size) == Path("web/index.html").read_bytes()
            return int(response.split()[1])

    assert status(page) == 200
    assert status(page.replace(b"GET / ", b"GET /test.html?debug ")) == 404
    assert status(page.replace(host, b"Host: localhost\r\nX-Forwarded-Host: " +
                               authority.encode() + b"\r\n")) == 403
    for bad in (b"", b"Origin: null\r\n", origin.replace(b"https:", b"http:"),
                origin.replace(b"masoi.", b"other.")):
        assert status(request.replace(origin, bad)) == 403
    assert status(request.replace(origin, origin * 2)) == 400
    assert status(request.replace(host, host * 2)) == 400
    if not ctx:
        assert status(page.replace(PROTO, b"")) == 403
        assert status(request.replace(PROTO, PROTO.replace(b"https", b"http"))) == 403
        assert status(request.replace(PROTO, PROTO * 2)) == 400
        assert status(handshake(address)) == 403
    print("PASS:", "HTTPS" if ctx else "tunnel", "page, host, origin and transport policy")


def game(address, ctx=None):
    with ExitStack() as stack:
        players = []
        for i in range(6):
            if ctx:
                sock = stack.enter_context(secure(address, ctx))
                upgrade(sock, address, host_name=HOST, tls=True)
            else:
                sock = stack.enter_context(client(address, tunnel=HOST))
            command(sock, "echo", {"text": "test"}, "INVALID_COMMAND")
            call(sock, "register", credentials(i))
            call(sock, "login", credentials(i))
            players.append(sock)
        code = command(players[0], "room.create")["code"]
        state(players[:1], code, [])
        for i, sock in enumerate(players[1:], 1):
            command(sock, "room.join", {"code": code})
            state(players[:i + 1], code, list(range(1, i + 1)))
        command(players[2], "chat.send", {"text": "Chào cả làng!"})
        for sock in players:
            assert event(sock, "chat.message")["text"] == "Chào cả làng!"
        game_id = command(players[0], "game.start")["gameId"]
        for i, sock in enumerate(players):
            data = event(sock, "game.state")
            assert data["gameId"] == game_id and data["code"] == code
            assert ("role" in data["self"]) == (i != 0)
            assert all("role" not in p for p in data["players"])
    print("PASS:", "WSS" if ctx else "tunnel", "six clients, auth, chat and private roles")


def transport(address, ctx):
    # Một kết nối chưa gửi ClientHello không được chặn những người chơi khác.
    with connect(address), secure(address, ctx) as sock:
        assert sock.version() in ("TLSv1.2", "TLSv1.3")
        item = frame(b'{"v":1,"type":"auth.me","id":"1","data":{}}')
        upgrade(sock, address, extra=item * 32, host_name=HOST, tls=True)
        for _ in range(32):
            assert json.loads(receive(sock))["data"]["code"] == "NOT_AUTHENTICATED"
        sock.sendall(frame(b"ok", opcode=9))
        assert receive(sock, opcode=10) == b"ok"
    with connect(address) as sock:
        sock.sendall(handshake(address, HOST, tls=True))
        try:
            assert not sock.recv(64).startswith(b"HTTP/")
        except ConnectionResetError:
            pass
    print("PASS: non-blocking TLS handshake, pipelined WSS frames, ping and plaintext rejection")


def main():
    config()
    with tempfile.TemporaryDirectory() as directory:
        cert, key = Path(directory) / "cert.pem", Path(directory) / "key.pem"
        subprocess.run(["openssl", "req", "-x509", "-newkey", "rsa:2048", "-noenc",
                        "-days", "1", "-subj", f"/CN={HOST}", "-addext",
                        f"subjectAltName=DNS:{HOST},DNS:localhost", "-keyout", key, "-out", cert],
                       check=True, capture_output=True)
        ctx = ssl.create_default_context(cafile=str(cert))
        with server(":memory:", options=["--tls", "localhost", cert, key]) as address:
            check("localhost", address[1], ctx)
        with server(":memory:", options=["--tls", HOST, cert, key]) as address:
            transport(address, ctx)
            check_policy(address, ctx)
            game(address, ctx)
    with server(":memory:", options=["--tunnel", HOST]) as address:
        check_policy(address)
        game(address)


if __name__ == "__main__":
    main()
