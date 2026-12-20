"""Kiểm thử TCP qua loopback với server riêng và cổng do kernel chọn."""

import select
import socket
import struct
import subprocess
import sys
import time
from contextlib import ExitStack


def connect(address):
    return socket.create_connection(address, timeout=5)


def receive(sock, length):
    result = bytearray()
    while len(result) < length:
        data = sock.recv(min(length - len(result), 65536))
        if not data:
            raise EOFError(f"Received {len(result)} of {length} bytes")
        result.extend(data)
    return result


def test_many_clients(address):
    with ExitStack() as stack:
        clients = [stack.enter_context(connect(address)) for _ in range(32)]
        messages = [f"Người chơi {i}\n".encode() for i in range(len(clients))]
        for client, message in zip(clients, messages):
            client.sendall(message)
        for client, message in zip(clients, messages):
            assert receive(client, len(message)) == message
        assert not select.select(clients, [], [], 0.1)[0], "Unexpected extra data"


def test_stream_and_half_close(address):
    payload = bytes(range(256)) * 1024
    with connect(address) as client:
        for start in range(0, len(payload), 997):
            client.sendall(payload[start:start + 997])
        client.shutdown(socket.SHUT_WR)
        assert receive(client, len(payload)) == payload
        assert client.recv(1) == b""


def test_slow_reader(address):
    with connect(address) as slow, connect(address) as active:
        slow.setsockopt(socket.SOL_SOCKET, socket.SO_SNDBUF, 32768)
        slow.settimeout(0.2)
        block = b"x" * 65536
        sent = 0
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            try:
                sent += slow.send(block)
            except TimeoutError:
                break
        else:
            raise AssertionError("Slow client never experienced backpressure")
        assert sent > 0
        message = b"still responsive"
        active.sendall(message)
        assert receive(active, len(message)) == message
        slow.settimeout(5)
        slow.shutdown(socket.SHUT_WR)
        assert receive(slow, sent) == b"x" * sent
        assert slow.recv(1) == b""


def test_reset_and_reuse(address):
    with connect(address) as survivor:
        for _ in range(150):
            with connect(address) as other:
                other.sendall(b"abc")
                assert receive(other, 3) == b"abc"
                other.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                other.sendall(b"reset")
        survivor.sendall(b"alive")
        assert receive(survivor, 5) == b"alive"


def test_capacity(address):
    with ExitStack() as stack:
        clients = []
        for _ in range(128):
            client = stack.enter_context(connect(address))
            client.sendall(b"a")
            assert receive(client, 1) == b"a"
            clients.append(client)
        with connect(address) as extra:
            assert extra.recv(1) == b""
        clients[0].sendall(b"ok")
        assert receive(clients[0], 2) == b"ok"


def main():
    server = subprocess.Popen([sys.argv[1], "--echo", "0"], stdout=subprocess.PIPE, text=True)
    try:
        if not select.select([server.stdout], [], [], 5)[0]:
            raise TimeoutError("Server did not start")
        line = server.stdout.readline().strip()
        assert line.startswith("Listening on 127.0.0.1:"), line
        address = ("127.0.0.1", int(line.rsplit(":", 1)[1]))
        for test in (test_many_clients, test_stream_and_half_close,
                     test_slow_reader, test_reset_and_reuse, test_capacity):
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
    assert server.returncode == 0, server.returncode
    print("PASS: shutdown")


if __name__ == "__main__":
    main()
