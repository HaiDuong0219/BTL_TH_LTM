"""Kiểm tra trang Ma Sói và /ws trên tên miền đã triển khai, không gửi mật khẩu."""

import http.client
import re
import socket
import ssl
import sys
from contextlib import closing

from test_auth import call
from test_ws import frame, upgrade


def check(host, port=443, ctx=None):
    ctx = ctx or ssl.create_default_context()
    with closing(http.client.HTTPSConnection(host, port, timeout=10, context=ctx)) as conn:
        conn.request("GET", "/")
        response = conn.getresponse()
        if response.status != 200 or b"/js/auth.js" not in response.read(65536):
            raise RuntimeError(f"HTTP {response.status}, không nhận được trang Ma Sói")
    print(f"HTTPS OK - https://{host}:{port}/")
    with socket.create_connection((host, port), timeout=10) as raw:
        with ctx.wrap_socket(raw, server_hostname=host) as sock:
            upgrade(sock, (host, port), host_name=host, tls=True)
            call(sock, "me", error="NOT_AUTHENTICATED")
            sock.sendall(frame(b"", opcode=8))
            print(f"WSS OK - {sock.version()}, HTTP 101, hello, auth.me")


if __name__ == "__main__":
    if len(sys.argv) != 2 or not re.fullmatch(r"[a-zA-Z0-9.-]{1,253}", sys.argv[1]):
        sys.exit("PUBLIC_HOST chỉ chứa tên miền, không có https://, cổng hay đường dẫn.")
    if not __debug__:
        sys.exit("Cần bật assert của Python để kiểm tra giao thức.")
    try:
        check(sys.argv[1])
    except (OSError, EOFError, AssertionError, RuntimeError, http.client.HTTPException) as error:
        sys.exit(f"Kiểm tra thất bại ({type(error).__name__}) {error}")
