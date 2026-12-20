"""Client thử nghiệm cho một phòng cục bộ. Chỉ server C điều khiển ván."""

import json
import os
import secrets
import select
import sys
from contextlib import ExitStack

from test_auth import call, client, server
from test_ws import frame, read_exact


def send(sock, name, data):
    message = {"v": 1, "id": secrets.token_hex(6), "type": name, "data": data}
    sock.sendall(frame(json.dumps(message).encode()))


def read_event(sock):
    opcode, size = read_exact(sock, 2)
    if size == 126:
        size = int.from_bytes(read_exact(sock, 2), "big")
    payload = read_exact(sock, size)
    if opcode == 0x89:
        sock.sendall(frame(payload, opcode=10))
    elif opcode == 0x81:
        return json.loads(payload)
    elif opcode == 0x88:
        raise EOFError("Server đã đóng kết nối của client thử.")
    return None


def play_night(sock, data):
    # Chỉ sử dụng thông tin mà một người chơi bình thường được nhận.
    player = data["self"]
    turn = {"gameId": data["gameId"], "phaseId": data["phaseId"]}
    candidates = [p for p in data["players"] if p["alive"] and p["id"] != player["id"]]
    actions = player["actions"]
    if "WOLF_PICK" in actions:
        targets = [p for p in candidates if p["id"] not in player["wolfIds"]]
        if targets:
            target = targets[0]
            send(sock, "chat.send", dict(turn, text="Mình chọn " + target["name"] + "."))
            send(sock, "game.action", dict(turn, action="WOLF_PICK", targetId=target["id"]))
    elif "SEER_CHECK" in actions and candidates:
        send(sock, "game.action", dict(turn, action="SEER_CHECK", targetId=candidates[0]["id"]))
    elif "GUARD" in actions:
        targets = [p for p in candidates if p["id"] != player.get("lastGuardId")]
        if targets:
            send(sock, "game.action", dict(turn, action="GUARD", targetId=targets[-1]["id"]))
    elif "HEAL" in actions:
        send(sock, "game.action", dict(turn, action="HEAL", targetId=player["victimId"]))


def play_vote(sock, data):
    if "VOTE" not in data["self"]["actions"]:
        return
    living = [p for p in data["players"] if p["alive"]]
    me = next(p for p in living if p["id"] == data["self"]["id"])
    if data["round"] == 1:
        # Bốn client đầu chia đều phiếu vào ghế 1 và 2.
        if me["seat"] > 4:
            return
        seat = 2 if me["seat"] in (1, 3) else 1
        target = next((p for p in living if p["seat"] == seat), None)
    else:
        target = living[0]
    if target and target != me:
        send(sock, "game.vote", {"gameId": data["gameId"], "phaseId": data["phaseId"],
                                 "targetId": target["id"]})


def play_interactions(sock, data):
    turn = {"gameId": data["gameId"], "phaseId": data["phaseId"]}
    me = next(p for p in data["players"] if p["id"] == data["self"]["id"])
    if not me["alive"]:
        if data["settings"]["deadChat"] and data["phase"] == "NIGHT":
            send(sock, "chat.dead", dict(turn, text="Mình cũng bị loại rồi. Cùng theo dõi làng nhé!"))
        return
    if data.get("skip") and me["seat"] <= 5:
        send(sock, "game.skip", dict(turn, agree=True))
    if data["phase"] == "VOTE":
        living = [p for p in data["players"] if p["alive"]]
        target = next((p for p in living if p["seat"] == 7), living[0])
        if target != me:
            send(sock, "game.vote", dict(turn, targetId=target["id"]))


def main():
    interactions = "--interactions" in sys.argv
    night = "--night" in sys.argv
    vote = "--vote" in sys.argv
    if vote:
        os.environ.setdefault("MASOI_FAST", "1")
    elif not night:
        os.environ["MASOI_FAST"] = "1"
    lan = sys.argv[4:6] if sys.argv[3:4] == ["--lan"] else None
    tunnel = sys.argv[4] if sys.argv[3:4] == ["--tunnel"] else None
    options = ["--tunnel", tunnel] if tunnel else []
    with server(":memory:", sys.argv[2], lan, options=options) as address, ExitStack() as stack:
        clients = []
        names = ["An", "Binh", "Chi", "Dung", "Ha"]
        if night or interactions:
            names.append("Linh")
        for name in names:
            sock = stack.enter_context(client(address, tunnel=tunnel))
            account = {"username": "Demo_" + name, "password": secrets.token_hex(16)}
            call(sock, "register", account)
            call(sock, "login", account)
            clients.append(sock)
        url = f"https://{tunnel}/" if tunnel else f"http://localhost:{address[1]}/"
        print(f"Mở {url} và đăng ký tài khoản thử để tạo phòng.", flush=True)
        if lan:
            print(f"LAN: http://{lan[0]}:{address[1]}/ (bind {lan[1]})", flush=True)
        print(f"{len(clients)} client đang chờ. Dùng tab khác để tham gia trước khi bắt đầu ván. Ctrl+C để dừng.", flush=True)
        send(clients[0], "room.list", {})
        code = None
        last_turn = {}
        while True:
            ready, _, _ = select.select(clients, [], [])
            for sock in ready:
                message = read_event(sock)
                if not message:
                    continue
                data = message["data"]
                if (night or vote or interactions) and message["type"] == "game.state":
                    turn = (data["gameId"], data["phaseId"])
                    if last_turn.get(sock) != turn:
                        last_turn[sock] = turn
                        if interactions:
                            play_interactions(sock, data)
                        elif vote:
                            play_vote(sock, data)
                        else:
                            play_night(sock, data)
                if not code and data.get("rooms"):
                    code = data["rooms"][0]["code"]
                    for player in clients:
                        send(player, "room.join", {"code": code})
                if message["type"] == "room.closed" and sock == clients[0]:
                    code = None
                    send(clients[0], "room.list", {})


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
