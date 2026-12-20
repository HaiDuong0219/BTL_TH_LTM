"""Điều phối Quick Tunnel và server C. Chạy từ Makefile trong Ubuntu WSL 2."""

import argparse
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

LOOPBACK = "127.0.0.1"
TUNNEL_URL = re.compile(r"https://([a-z0-9-]+\.trycloudflare\.com)(?=[/\s|]|$)")


def game_database(demo):
    if demo:
        return ":memory:"
    custom = os.getenv("MASOI_DB")
    if custom == ":memory:":
        raise RuntimeError("Hãy bỏ MASOI_DB=:memory: để make online lưu tài khoản vào tệp.")
    if custom:
        return custom
    folder = Path.home() / ".local" / "share" / "masoi"
    folder.mkdir(mode=0o700, parents=True, exist_ok=True)
    return str(folder / "internet.db")


def start(args, log, *, env=None):
    # Tách nhóm để Ctrl+C chỉ dừng các tiến trình của phiên này, kể cả client demo.
    with log.open("wb") as output:
        return subprocess.Popen(args, stdout=output, stderr=subprocess.STDOUT,
                                stdin=subprocess.DEVNULL, start_new_session=True, env=env)


def stop(process):
    if process is None:
        return
    try:
        os.killpg(process.pid, signal.SIGTERM)
        process.wait(timeout=4)
    except subprocess.TimeoutExpired:
        os.killpg(process.pid, signal.SIGKILL)
        process.wait()
    except ProcessLookupError:
        process.wait()


def ensure_running(process, name, log):
    if process.poll() is not None:
        details = log.read_text(errors="replace").strip().splitlines()[-5:]
        raise RuntimeError(f"{name} đã dừng.\n" + "\n".join(details))


def get_host(tunnel, log):
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        ensure_running(tunnel, "cloudflared", log)
        match = TUNNEL_URL.search(log.read_text(errors="replace"))
        if match:
            return match.group(1)
        time.sleep(0.25)
    raise RuntimeError("Không nhận được URL sau 60 giây. Kiểm tra mạng và cấu hình cloudflared.")


def check_public(host, check_processes):
    # DNS và đường hầm có thể chưa sẵn sàng ngay khi Cloudflare cấp URL.
    deadline = time.monotonic() + 90
    error = ""
    while time.monotonic() < deadline:
        check_processes()
        try:
            result = subprocess.run([sys.executable, "tests/check_internet.py", host],
                                    capture_output=True, text=True, timeout=15)
            if result.returncode == 0:
                check_processes()
                return
            error = result.stderr.strip()
        except subprocess.TimeoutExpired:
            error = "Hết thời gian chờ phản hồi."
        time.sleep(2)
    raise RuntimeError(f"Không xác nhận được HTTPS và WSS.\n{error}")


def show_link(host, port, demo):
    url = f"https://{host}/"
    png = Path(f"build/ma-soi-{port}.png")
    subprocess.run(["qrencode", "-l", "M", "-s", "9", "-o", str(png), url], check=True)
    print("\nMA SÓI ONLINE  ·  HTTPS và WSS đã kết nối")
    print("Demo với 5 người chơi tự động" if demo else "1 quản trò và 5–10 người chơi")
    print(f"\n{url}\n")
    subprocess.run(["qrencode", "-l", "M", "-t", "ANSIUTF8", url], check=True)
    print(f"Ảnh QR đã lưu tại {png.resolve()}")
    print("Ai có link cũng có thể đăng ký. Chỉ chia sẻ với nhóm chơi.")
    print("Giữ terminal mở. Nhấn Ctrl+C để dừng tunnel và server.")


def start_game(host, port, demo, log, database):
    args = ["./build/server", "--tunnel", host, str(port)]
    if demo:
        args = [sys.executable, "tests/demo_game.py", "./build/server", str(port),
                "--tunnel", host, "--vote"]
    return start(args, log, env=dict(os.environ, MASOI_DB=database))


def run(port, demo, directory):
    database = game_database(demo)
    if demo:
        print("Tài khoản và avatar chỉ lưu trong RAM.")
    else:
        print(f"Tài khoản và avatar lưu trong SQLite tại {database}")
    tunnel_log = directory / "cloudflared.log"
    game_log = directory / "game.log"
    tunnel = game = None
    try:
        # Giữ cổng trống trong lúc lấy tên miền để tránh công khai nhầm dịch vụ.
        with socket.socket() as reserved:
            try:
                reserved.bind((LOOPBACK, port))
            except OSError as error:
                raise RuntimeError(f"Không thể dùng cổng {port}. Chạy lại không kèm PORT.") from error
            port = reserved.getsockname()[1]
            print(f"Đang tạo Quick Tunnel cho Ma Sói tại {LOOPBACK}:{port} ...")
            tunnel = start(["cloudflared", "tunnel", "--no-autoupdate", "--url",
                            f"http://{LOOPBACK}:{port}"], tunnel_log)
            host = get_host(tunnel, tunnel_log)

        game = start_game(host, port, demo, game_log, database)

        def check_processes():
            ensure_running(tunnel, "cloudflared", tunnel_log)
            ensure_running(game, "Game", game_log)

        print("Đang khởi động server C và kiểm tra HTTPS/WSS qua Internet ...")
        check_public(host, check_processes)
        show_link(host, port, demo)
        while True:
            check_processes()
            time.sleep(1)
    finally:
        for sig in (signal.SIGINT, signal.SIGTERM, signal.SIGHUP):
            signal.signal(sig, signal.SIG_IGN)
        stop(tunnel)
        stop(game)


def interrupt(signum, frame):
    raise KeyboardInterrupt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=0)
    parser.add_argument("--demo", action="store_true")
    args = parser.parse_args()
    if not 0 <= args.port <= 65535:
        parser.error("Cổng phải nằm trong khoảng 0–65535.")
    if not shutil.which("cloudflared"):
        sys.exit("Thiếu cloudflared. Xem mục 2 trong docs/internet.md.")
    if not shutil.which("qrencode"):
        sys.exit("Thiếu qrencode. Chạy sudo apt install qrencode trong Ubuntu.")
    signal.signal(signal.SIGTERM, interrupt)
    signal.signal(signal.SIGHUP, interrupt)
    try:
        with tempfile.TemporaryDirectory(prefix="masoi-") as temp:
            run(args.port, args.demo, Path(temp))
    except KeyboardInterrupt:
        print("\nĐã dừng phiên Ma Sói.")
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        sys.exit(f"Lỗi mở phiên Ma Sói. {error}")


if __name__ == "__main__":
    main()
