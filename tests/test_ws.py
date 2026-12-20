"""Test HTTP và WebSocket qua TCP thật, không cần cài thêm module Python."""

import json
import os
import select
import socket
import struct
import subprocess
import sys
import time
from contextlib import ExitStack


def connect(address):
    return socket.create_connection(address, timeout=5)


def read_exact(sock, n):
    data = bytearray()
    while len(data) < n:
        chunk = sock.recv(n - len(data))
        if not chunk:
            raise EOFError(f"Expected {n} bytes, received {len(data)}")
        data.extend(chunk)
    return bytes(data)


def headers(sock):
    data = bytearray()
    while not data.endswith(b"\r\n\r\n"):
        data.extend(read_exact(sock, 1))
        assert len(data) <= 8192
    return bytes(data)


def handshake(address, host_name="localhost", *, tunnel=None, tls=False):
    host = tunnel or (host_name if tls and address[1] == 443 else f"{host_name}:{address[1]}")
    scheme = "https" if tls or tunnel else "http"
    forwarded = "X-Forwarded-Proto: https\r\n" if tunnel else ""
    return (f"GET /ws HTTP/1.1\r\nHost: {host}\r\nOrigin: {scheme}://{host}\r\n{forwarded}"
            "Connection: keep-alive, Upgrade\r\nuPgRaDe: WebSocket\r\n"
            "Sec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n").encode()


def frame(data, opcode=1, fin=True):
    mask = os.urandom(4)
    n = len(data)
    prefix = bytes([opcode | (128 if fin else 0)])
    prefix += bytes([128 | n]) if n < 126 else b"\xfe" + struct.pack("!H", n)
    return prefix + mask + bytes(ch ^ mask[i % 4] for i, ch in enumerate(data))


def receive(sock, opcode=1):
    first, n = read_exact(sock, 2)
    while first == 0x89 and opcode == 1:
        assert n <= 125
        sock.sendall(frame(read_exact(sock, n), opcode=10))
        first, n = read_exact(sock, 2)
    assert first == 128 | opcode and n < 127, (first, n)
    if n == 126:
        n = int.from_bytes(read_exact(sock, 2), "big")
        assert n >= 126
    return read_exact(sock, n)


def upgrade(sock, address, extra=b"", host_name="localhost", *, tunnel=None, tls=False):
    request = handshake(address, host_name, tunnel=tunnel, tls=tls)
    sock.sendall(request[:17])
    sock.sendall(request[17:] + extra)
    response = headers(sock)
    assert response.startswith(b"HTTP/1.1 101 "), response.splitlines()[0]
    assert any(line.partition(b":")[0].lower() == b"sec-websocket-accept" and
               line.partition(b":")[2].strip() == b"s3pPLMBiTxaQ9kYGzzhZRbK+xOo="
               for line in response.splitlines())
    assert json.loads(receive(sock)) == {"type": "hello", "v": 1, "data": {"maxMessageBytes": 16384}}


def echo(text):
    return json.dumps({"v": 1, "id": "1", "type": "echo", "data": {"text": text}},
                      ensure_ascii=False).encode()


def test_http(address):
    for path, mime in [("/", "text/html"), ("/test.html", "text/html"),
                       ("/css/auth.css", "text/css"), ("/js/auth.js", "text/javascript"),
                       ("/css/room.css", "text/css"), ("/js/room.js", "text/javascript"),
                       ("/css/game.css", "text/css"), ("/js/game.js", "text/javascript"),
                       ("/js/interactions.js", "text/javascript"),
                       ("/js/scene.js", "text/javascript"), ("/js/portraits.js", "text/javascript"),
                       ("/assets/moon-pack.svg", "image/svg+xml"),
                       ("/css/style.css", "text/css"),
                       ("/js/socket.js", "text/javascript"), ("/assets/forest.svg", "image/svg+xml")]:
        with connect(address) as sock:
            sock.sendall(f"GET {path}?v=2 HTTP/1.1\r\nHost: 127.0.0.1:{address[1]}\r".encode())
            assert not select.select([sock], [], [], 0.02)[0]
            sock.sendall(b"\n\r\n")
            response = headers(sock)
            assert response.startswith(b"HTTP/1.1 200 ")
            assert f"Content-Type: {mime};".encode() in response
            length = int(response.split(b"Content-Length: ")[1].split(b"\r")[0])
            with open("web" + ("/index.html" if path == "/" else path), "rb") as file:
                assert read_exact(sock, length) == file.read()
            assert sock.recv(1) == b""


def test_http_errors(address):
    request = handshake(address)
    cases = [
        (request.replace(b"GET /ws", b"GET /../Makefile"), 404),
        (request.replace(b"GET", b"POST"), 405),
        (request.replace(b"Version: 13", b"Version: 12"), 426),
        (request.replace(b"keep-alive, Upgrade", b"NotUpgrade"), 426),
        (request.replace(b"Origin: http://localhost", b"Origin: http://other"), 403),
        (request.replace(b"Host: localhost", b"Host: other"), 403),
        (request.replace(b"dGhl", b"abcd?"), 400),
        (request.replace(b"Origin:", b"Host: abc\r\nOrigin:"), 400),
        (b"GET / HTTP/1.1\r\nX: " + b"a" * 8192, 431),
    ]
    for data, code in cases:
        with connect(address) as sock:
            sock.sendall(data)
            assert headers(sock).startswith(f"HTTP/1.1 {code} ".encode())


def test_stream(address):
    with connect(address) as sock:
        data = echo("Xin chào Ma Sói 🐺")
        upgrade(sock, address, frame(data) + frame(echo("2")))
        assert receive(sock) == data and receive(sock) == echo("2")
        large = echo("a" * (16384 - len(echo(""))))
        packet = frame(large)
        for i in range(0, len(packet), 113):
            sock.sendall(packet[i:i + 113])
        assert receive(sock) == large
        sock.sendall(frame(b"\x03\xe8bye", 8))
        assert receive(sock, 8) == b"\x03\xe8bye"
        assert sock.recv(1) == b""


def test_fragmentation(address):
    with connect(address) as sock:
        upgrade(sock, address)
        text = echo("Đêm trăng")
        split = text.index("Đ".encode()) + 1
        sock.sendall(frame(text[:split], fin=False) + frame(b"test", 9))
        assert receive(sock, 10) == b"test"
        sock.sendall(frame(b"", 10) + frame(text[split:], 0))
        assert receive(sock) == text


def test_protocol_errors(address):
    for data, code in [
        (b"\x81\x00", 1002), (frame(b"", 0), 1002), (frame(b"", 9, False), 1002),
        (frame(b"x", 8), 1002), (frame(b"\x03\xed", 8), 1002),
        (frame(b"a", 2), 1003), (frame(b"\xed\xa0\x80"), 1007),
        (frame(b"\x03\xe8\xff", 8), 1007),
        (b"\x81\xff" + struct.pack("!Q", 65536), 1009),
        (b"\x81\xfe\x00\x01", 1002),
        (frame(b"a" * 16384, fin=False) + frame(b"x", 0), 1009),
    ]:
        with connect(address) as sock:
            upgrade(sock, address)
            sock.sendall(data)
            assert receive(sock, 8) == struct.pack("!H", code)


def test_json(address):
    with connect(address) as sock:
        upgrade(sock, address)
        sock.sendall(frame(b"{") + frame(b'{"id":"2","type":"unknown"}') + frame(echo("OK")))
        assert json.loads(receive(sock))["data"]["code"] == "INVALID_JSON"
        error = json.loads(receive(sock))
        assert error["id"] == "2" and error["data"]["code"] == "INVALID_COMMAND"
        assert receive(sock) == echo("OK")


def test_clients(address):
    with ExitStack() as stack:
        clients = [stack.enter_context(connect(address)) for _ in range(16)]
        for sock in clients:
            upgrade(sock, address)
        for i, sock in enumerate(clients):
            sock.sendall(frame(echo(str(i))))
        for i, sock in enumerate(clients):
            assert receive(sock) == echo(str(i))
        assert not select.select(clients, [], [], 0.1)[0]


def test_timeout(address):
    with connect(address) as sock:
        sock.settimeout(8)
        start = time.monotonic()
        sock.sendall(b"GET /ws HTTP/1.1\r\n")
        assert sock.recv(1) == b"" and time.monotonic() - start >= 4.5


def main():
    server = subprocess.Popen([sys.argv[1], "0"], stdout=subprocess.PIPE, text=True,
                              env=dict(os.environ, MASOI_DB=":memory:"))
    try:
        assert select.select([server.stdout], [], [], 5)[0], "Startup timed out"
        line = server.stdout.readline().strip()
        assert line.startswith("Listening on 127.0.0.1:"), line
        address = ("127.0.0.1", int(line.rsplit(":", 1)[1]))
        for test in (test_http, test_http_errors, test_stream, test_fragmentation,
                     test_protocol_errors, test_json, test_clients, test_timeout):
            test(address)
            print("PASS:", test.__name__)
    finally:
        server.terminate()
        try:
            server.wait(timeout=3)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait()
            raise
        server.stdout.close()
    assert server.returncode == 0


if __name__ == "__main__":
    main()
