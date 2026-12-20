"""Khởi động lại cả hai chế độ với HOME tạm, không mở Cloudflare Tunnel."""

import os
import socket
import time
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

import online
from test_auth import call, client
from test_room import command, credentials


@contextmanager
def session(folder, host, demo=False):
    log = folder / "game.log"
    with socket.socket() as reserved:
        reserved.bind((online.LOOPBACK, 0))
        address = reserved.getsockname()
    database = online.game_database(demo)
    process = online.start_game(host, address[1], demo, log, database)
    try:
        ready = "5 client" if demo else "Listening on"
        deadline = time.monotonic() + 12
        while ready not in log.read_text():
            online.ensure_running(process, "Game", log)
            if time.monotonic() >= deadline:
                raise TimeoutError(log.read_text())
            time.sleep(0.05)
        with client(address, tunnel=host) as sock:
            yield sock
    finally:
        online.stop(process)


def check_storage(folder):
    account = credentials(1)
    db = folder / ".local/share/masoi/internet.db"
    with session(folder, "first.example.test") as sock:
        call(sock, "register", account)
        user = call(sock, "login", account)
        command(sock, "profile.avatar", {"avatar": 9})
    assert db.is_file()
    with session(folder, "second.example.test") as sock:
        saved = call(sock, "login", account)
        assert saved["userId"] == user["userId"] and saved["avatar"] == 9
    print("PASS: online keeps account and avatar after restart with a new host")

    # Kể cả khi môi trường trỏ tới tệp thật, demo phải dùng SQLite trong RAM.
    with patch.dict(os.environ, MASOI_DB=str(db)):
        with session(folder, "demo.example.test", demo=True) as sock:
            call(sock, "register", account)
            call(sock, "login", account)
            command(sock, "profile.avatar", {"avatar": 4})
        with session(folder, "next.example.test", demo=True) as sock:
            call(sock, "login", account, "INVALID_CREDENTIALS")
        with session(folder, "third.example.test") as sock:
            assert call(sock, "login", account)["avatar"] == 9
    print("PASS: online-demo forgets accounts after restart and leaves online data intact")


if __name__ == "__main__":
    with TemporaryDirectory() as home, patch.dict(os.environ, HOME=home, MASOI_DB=""):
        check_storage(Path(home))
