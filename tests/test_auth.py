"""Kiểm tra tài khoản qua WebSocket với SQLite tạm, không đụng vào data/users.db."""

import json
import os
import select
import sqlite3
import subprocess
import sys
import tempfile
from contextlib import closing, contextmanager
from itertools import count
from pathlib import Path

from test_ws import connect, echo, frame, receive, upgrade


IDS = count(1)
PASSWORD = "Đêm trăng 🐺 số 3"
ACCOUNT = {"username": "Soi_03", "password": PASSWORD}


@contextmanager
def server(path, port=0, lan=None, *, options=()):
    if lan:
        options = ["--lan", *lan]
    process = subprocess.Popen([sys.argv[1], *options, str(port)], stdout=subprocess.PIPE, text=True,
                               env=dict(os.environ, MASOI_DB=str(path)))
    try:
        assert select.select([process.stdout], [], [], 8)[0]
        line = process.stdout.readline().strip()
        if not line.startswith("Listening on 127.0.0.1:"):
            raise RuntimeError("Server không khởi động được. Kiểm tra cổng hoặc chạy PORT=9090.")
        yield ("127.0.0.1", int(line.split(":")[-1]))
    finally:
        process.terminate()
        try:
            process.wait(timeout=4)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            raise
        process.stdout.close()
    assert process.returncode == 0


@contextmanager
def client(address, *, tunnel=None):
    with connect(address) as sock:
        upgrade(sock, address, tunnel=tunnel)
        yield sock


def send(sock, action, data):
    request_id = str(next(IDS))
    message = {"v": 1, "id": request_id, "type": "auth." + action, "data": data}
    sock.sendall(frame(json.dumps(message, ensure_ascii=False).encode()))
    return request_id


def result(sock, request_id, error=None):
    response = json.loads(receive(sock))
    assert response["v"] == 1 and response["id"] == request_id, response
    assert "password" not in str(response) and PASSWORD not in str(response)
    if error:
        assert response["type"] == "error" and response["data"]["code"] == error, response
    else:
        assert response["type"] == "ok", response
    return response["data"]


def call(sock, action, data=None, error=None):
    return result(sock, send(sock, action, data or {}), error)


def test_validation(address):
    with client(address) as sock:
        call(sock, "me", error="NOT_AUTHENTICATED")
        call(sock, "login", {"username": "fake"}, "INVALID_COMMAND")
        call(sock, "login", dict(ACCOUNT, userId=1), "INVALID_COMMAND")
        for name in ("ab", "x" * 25, "bad name", "a'b"):
            call(sock, "register", dict(ACCOUNT, username=name), "INVALID_USERNAME")
        for password in ("🐺" * 7, "a" * 129):
            call(sock, "register", dict(ACCOUNT, password=password), "INVALID_PASSWORD")


def test_registration(address):
    with client(address) as a, client(address) as b:
        first = send(a, "register", ACCOUNT)
        second = send(b, "register", dict(ACCOUNT, username="soi_03"))
        # Hai yêu cầu cùng tên có thể tới worker theo bất kỳ thứ tự nào.
        replies = [json.loads(receive(a)), json.loads(receive(b))]
        assert [r["id"] for r in replies] == [first, second]
        assert sorted(r["type"] for r in replies) == ["error", "ok"]
        assert any(r["data"].get("code") == "USERNAME_TAKEN" for r in replies)
        call(a, "me", error="NOT_AUTHENTICATED")
        call(b, "me", error="NOT_AUTHENTICATED")
        call(a, "register", dict(ACCOUNT, username="Lang_02"))


def test_storage(path):
    with closing(sqlite3.connect(path)) as db:
        rows = db.execute("SELECT username, password_hash FROM users").fetchall()
    assert len(rows) == 2 and rows[0][1] != rows[1][1]
    assert all(value.startswith("$argon2id$") for _, value in rows)
    assert PASSWORD.encode() not in path.read_bytes()


def test_login(address):
    with client(address) as a:
        call(a, "login", dict(ACCOUNT, password="wrong-form-test"), "INVALID_CREDENTIALS")
        call(a, "login", dict(ACCOUNT, username="Nobody"), "INVALID_CREDENTIALS")
        user = call(a, "login", ACCOUNT)
        assert user["username"].lower() == "soi_03" and user["userId"] > 0
        assert call(a, "me") == user
        call(a, "login", ACCOUNT, "ALREADY_LOGGED_IN")
        call(a, "logout")
        call(a, "me", error="NOT_AUTHENTICATED")
        call(a, "logout", error="NOT_AUTHENTICATED")
        return user


def test_sessions(address, user):
    with client(address) as a, client(address) as b:
        assert call(a, "login", ACCOUNT) == user
        call(b, "login", dict(ACCOUNT, password="invalid-login"), "INVALID_CREDENTIALS")
        assert call(a, "me") == user
        assert call(b, "login", dict(ACCOUNT, username="SOI_03")) == user
        assert receive(a, 8) == (4001).to_bytes(2, "big")
        assert a.recv(1) == b""
        assert call(b, "me") == user
    with client(address) as c:
        call(c, "me", error="NOT_AUTHENTICATED")


def test_worker(address, path):
    with client(address) as a, client(address) as b, closing(sqlite3.connect(path)) as db:
        # Khóa SQLite tạm thời để chứng minh poll vẫn phục vụ kết nối khác.
        db.execute("BEGIN EXCLUSIVE")
        first = send(a, "login", ACCOUNT)
        call(a, "login", ACCOUNT, "AUTH_PENDING")
        b.sendall(frame(echo("Vẫn nhận tin")))
        assert receive(b) == echo("Vẫn nhận tin")
        assert not select.select([a], [], [], 0.05)[0]
        db.rollback()
        assert result(a, first)["userId"] > 0


def test_disconnected_request(address, path):
    with closing(sqlite3.connect(path)) as db:
        db.execute("BEGIN EXCLUSIVE")
        with client(address) as old:
            send(old, "login", ACCOUNT)
            call(old, "me", error="AUTH_PENDING")
        with client(address) as new:
            db.rollback()
            call(new, "register", dict(ACCOUNT, username="NoSession"))
            call(new, "me", error="NOT_AUTHENTICATED")


def test_limits(address):
    with client(address) as sock:
        data = dict(ACCOUNT, username="Limit_01")
        for _ in range(8):
            call(sock, "login", data, "INVALID_CREDENTIALS")
        call(sock, "login", data, "RATE_LIMITED")


def main():
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "test.db"
        with server(path) as address:
            for test in (test_validation, test_registration):
                test(address)
                print("PASS:", test.__name__)
        test_storage(path)
        print("PASS: Argon2id and distinct salts")
        with server(path) as address:
            user = test_login(address)
            print("PASS: persistence, login and logout")
            test_sessions(address, user)
            print("PASS: session replacement and disconnect")
            test_worker(address, path)
            print("PASS: non-blocking authentication")
            test_disconnected_request(address, path)
            print("PASS: stale request ignored")
            test_limits(address)
            print("PASS: rate limit")


if __name__ == "__main__":
    main()
