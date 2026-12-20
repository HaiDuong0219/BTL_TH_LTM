"""Kiểm thử sảnh, quyền quản trò và chat bằng các WebSocket độc lập."""

import json
import select
from contextlib import ExitStack
from itertools import count

from test_auth import call, client, server
from test_ws import frame, receive

IDS = count(1)


def command(sock, name, data=None, error=None):
    request_id = str(next(IDS))
    payload = {"v": 1, "id": request_id, "type": name, "data": data or {}}
    sock.sendall(frame(json.dumps(payload, ensure_ascii=False).encode()))
    reply = json.loads(receive(sock))
    assert reply.get("id") == request_id, (name, reply)
    if error:
        assert reply["type"] == "error" and reply["data"]["code"] == error, reply
    else:
        assert reply["type"] == "ok", reply
    return reply["data"]


def event(sock, name):
    message = json.loads(receive(sock))
    assert message["type"] == name and "id" not in message, message
    return message["data"]


def silent(*clients):
    assert not select.select(clients, [], [], 0.1)[0], "Unexpected event"


def state(clients, code, seats):
    for sock in clients:
        data = event(sock, "room.state")
        assert data["code"] == code and data["capacity"] == 10
        assert [p["seat"] for p in data["players"]] == seats
        assert data["hostId"] not in [p["id"] for p in data["players"]]


def credentials(n):
    return {"username": f"Player_{n}", "password": "Local test only 04"}


def main():
    with server(":memory:") as address, ExitStack() as stack:
        sockets = [stack.enter_context(client(address)) for _ in range(13)]
        host, a, b, *others = sockets
        for name in ("room.create", "room.join", "room.list", "room.kick", "room.invite", "chat.send"):
            command(a, name, error="NOT_AUTHENTICATED")
        ids = []
        for i, sock in enumerate(sockets):
            call(sock, "register", credentials(i))
            ids.append(call(sock, "login", credentials(i))["userId"])
        command(a, "chat.send", {"text": "hello"}, "NOT_IN_ROOM")
        command(a, "room.join", {"code": "0000"}, "ROOM_NOT_FOUND")
        print("PASS: authenticated room commands")

        assert command(a, "room.list") == {"rooms": []}
        code = command(host, "room.create")["code"]
        assert len(code) == 4
        state([host], code, [])
        rooms = event(a, "lobby.state")["rooms"]
        assert rooms == [{"code": code, "count": 0, "hostName": "Player_0", "capacity": 10}]
        command(host, "room.create", error="ALREADY_IN_ROOM")
        command(host, "room.invite", {"username": "Nobody"}, "PLAYER_OFFLINE")
        command(host, "room.invite", {"username": "player_1"})
        assert event(a, "room.invited") == {"code": code, "hostName": "Player_0"}
        silent(b)
        assert command(a, "room.join", {"code": code.lower()})["seat"] == 1
        state([host, a], code, [1])
        print("PASS: live lobby, targeted invitation and join")

        command(a, "room.create", error="ALREADY_IN_ROOM")
        command(a, "room.join", {"code": code}, "ALREADY_IN_ROOM")
        command(a, "room.invite", {"username": "Player_2"}, "FORBIDDEN")
        command(a, "room.kick", {"targetId": ids[0]}, "FORBIDDEN")
        command(host, "room.invite", {"username": "Player_1"}, "PLAYER_BUSY")
        command(host, "room.kick", {"targetId": ids[0]}, "INVALID_TARGET")
        code2 = command(b, "room.create")["code"]
        assert code2 != code
        state([b], code2, [])
        command(host, "room.kick", {"targetId": ids[2]}, "INVALID_TARGET")
        print("PASS: host permissions and membership")

        text = "Xin chào 🐺 <b>làng</b>"
        command(a, "chat.send", {"text": text, "senderId": ids[0]}, "INVALID_COMMAND")
        command(a, "chat.send", {"text": text, "code": code2}, "INVALID_COMMAND")
        for bad in ("", "   ", "a\nb", "🐺" * 301):
            command(a, "chat.send", {"text": bad}, "INVALID_MESSAGE")
        for i in range(8):
            value = text if not i else "🐺" * 300
            command(a, "chat.send", {"text": value})
            for sock in (host, a):
                assert event(sock, "chat.message") == {
                    "code": code, "senderId": ids[1], "username": "Player_1", "text": value
                }
        command(a, "chat.send", {"text": "9"}, "CHAT_RATE_LIMITED")
        silent(b, others[0])
        command(b, "chat.send", {"text": "Phòng B"})
        assert event(b, "chat.message")["code"] == code2
        silent(host, a)
        print("PASS: chat isolation, sender, UTF-8 and rate limit")

        command(host, "room.kick", {"targetId": ids[1]})
        assert event(a, "room.removed")["code"] == code
        state([host], code, [])
        command(a, "chat.send", {"text": text}, "NOT_IN_ROOM")
        command(host, "chat.send", {"text": "Sau khi loại"})
        event(host, "chat.message")
        silent(a)
        command(b, "room.leave")
        print("PASS: removal stops chat delivery")

        members = [host]
        for seat, sock in enumerate(sockets[1:11], 1):
            assert command(sock, "room.join", {"code": code})["seat"] == seat
            members.append(sock)
            state(members, code, list(range(1, seat + 1)))
        extra = sockets[11]
        command(extra, "room.join", {"code": code}, "ROOM_FULL")
        command(host, "room.invite", {"username": "Player_11"}, "ROOM_FULL")
        command(b, "room.leave")
        members.remove(b)
        state(members, code, [1] + list(range(3, 11)))
        assert command(extra, "room.join", {"code": code}) == {"seat": 2}
        members.append(extra)
        state(members, code, list(range(1, 11)))
        print("PASS: 10 seats plus host, full room and stable seat numbers")

        extra.close()
        members.remove(extra)
        state(members, code, [1] + list(range(3, 11)))
        call(a, "logout")
        members.remove(a)
        state(members, code, list(range(3, 11)))
        command(host, "room.leave")
        for sock in members[1:]:
            assert event(sock, "room.closed")["code"] == code
        command(b, "room.join", {"code": code}, "ROOM_NOT_FOUND")
        print("PASS: disconnect, logout and room closure")

        code = command(host, "room.create")["code"]
        state([host], code, [])
        command(b, "room.join", {"code": code})
        state([host, b], code, [1])
        replacement = sockets[12]
        call(replacement, "logout")
        call(replacement, "login", credentials(0))
        assert receive(host, 8) == (4001).to_bytes(2, "big")
        assert event(b, "room.closed")["code"] == code
        code = command(replacement, "room.create")["code"]
        state([replacement], code, [])
        command(b, "room.join", {"code": code})
        state([replacement, b], code, [1])
        replacement.close()
        assert event(b, "room.closed")["code"] == code
        assert command(b, "room.list")["rooms"] == []
        print("PASS: host session replacement and abrupt disconnect")


if __name__ == "__main__":
    main()
