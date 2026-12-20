"""Đo tải trên tiến trình con cục bộ, không nhận địa chỉ máy chủ bên ngoài."""

import csv
import json
import math
import os
import select
import sys
import time
from contextlib import ExitStack
from pathlib import Path

from test_auth import client, server
from test_integration import FullRoom
from test_room import event
from test_ws import frame, receive


def measure(peers, rounds, game=False, seconds=0):
    # Mỗi lượt gửi một yêu cầu cho mỗi socket trước khi đọc phản hồi.
    count = len(peers)
    kind = "state.get" if game else "echo"
    samples = []
    turn = 0
    while True:
        if turn == 1:
            start = time.perf_counter()
        packets = {}
        for index, sock in enumerate(peers):
            data = {} if game else {"text": f"load-{index:03d}"}
            message = {"v": 1, "id": f"{turn:03d}-{index:03d}", "type": kind, "data": data}
            packets[sock] = (frame(json.dumps(message).encode()), message)
        pending = {}
        for sock, (packet, _) in packets.items():
            pending[sock] = time.perf_counter()
            sock.sendall(packet)
        while pending:
            ready, _, _ = select.select(list(pending), [], [], 5)
            if not ready:
                raise TimeoutError(f"{kind}: {len(pending)} clients still waiting")
            for sock in ready:
                reply = json.loads(receive(sock))
                request = packets[sock][1]
                if game:
                    assert reply["type"] == "ok" and reply["id"] == request["id"]
                    room, seat = peers[sock]
                    room.check(event(sock, "game.state"), seat)
                else:
                    assert reply == request
                elapsed = time.perf_counter() - pending.pop(sock)
                if turn:
                    samples.append(1000 * elapsed)
        if turn >= rounds and time.perf_counter() - start >= seconds:
            break
        turn += 1
    duration = time.perf_counter() - start
    samples.sort()

    def percentile(q):
        return round(samples[math.ceil(q * len(samples)) - 1], 3)

    assert len(samples) == count * turn
    row = [kind, count, turn, len(samples), round(duration, 4),
           round(len(samples) / duration, 1), percentile(.5), percentile(.95),
           percentile(.99), percentile(1)]
    print(*row, sep=",", flush=True)
    return row


def main():
    rounds = int(sys.argv[2])
    if not 1 <= rounds <= 100:
        raise SystemExit("ROUNDS phải nằm trong khoảng 1–100")
    os.environ["MASOI_FAST"] = "0"
    columns = ["command", "clients", "rounds", "verified", "seconds",
               "requests_per_s", "p50_ms", "p95_ms", "p99_ms", "max_ms"]
    print(*columns, sep=",")
    rows = []
    for count in (1, 32, 64, 128):
        with server(":memory:") as address, ExitStack() as stack:
            sockets = [stack.enter_context(client(address)) for _ in range(count)]
            rows.append(measure(sockets, rounds))
    with server(":memory:") as address, ExitStack() as stack:
        rooms = [FullRoom(address, stack, i * 11) for i in range(6)]
        peers = {}
        for room in rooms:
            room.start()
            for seat, sock in room.members.items():
                peers[sock] = (room, seat)
        rows.append(measure(peers, rounds, game=True, seconds=10))
    with Path("build/load.csv").open("w", newline="", encoding="utf-8") as output:
        csv.writer(output).writerows([columns, *rows])
    print("PASS: verified every response, saved build/load.csv")


if __name__ == "__main__":
    main()
