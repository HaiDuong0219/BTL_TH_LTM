# Giai đoạn 9 · Chơi Ma Sói qua Internet

Một máy Windows 11 chạy Ubuntu 24.04 WSL 2. Người chơi trên mạng khác chỉ cần trình duyệt và liên kết HTTPS. Máy chủ cũng dùng chính liên kết đó.

## Khởi động bằng một lệnh

Trong Ubuntu WSL 2 trên máy hiện tại, chạy lệnh sau ở bất kỳ thư mục nào.

```bash
make -C /mnt/d/2026.1/BTL_TH_LTM online
```

Nếu đã ở thư mục dự án, chỉ cần `make online`. Khi thử với laptop và điện thoại, dùng `make online-demo` để thêm 5 client tự động. Trên máy mới, cài các gói ở mục 1 và `cloudflared` ở mục 2 trước lần chạy đầu tiên.

1. Make build lại C Server nếu cần. [Script](../scripts/online.py) chọn cổng trống trên `127.0.0.1`, lấy tên miền Quick Tunnel, khởi chạy server và thử cả HTTPS lẫn WSS qua tên miền vừa nhận. Có thể yêu cầu một cổng cụ thể bằng `make online PORT=9181`. Nếu cổng đã có dịch vụ, script dừng trước khi mở tunnel.
2. Khi terminal hiện link và mã QR, mở link trên laptop và quét mã bằng điện thoại dùng 4G/5G. Nếu terminal hẹp, mở ảnh `build/ma-soi-<cổng>.png` theo đường dẫn vừa in. Mã chỉ chứa URL của phiên. Đăng nhập hai tài khoản khác nhau và vào cùng phòng như mục 4.
3. Giữ máy chủ thức và terminal mở trong suốt buổi chơi. Nhấn **Ctrl+C** để đóng cả tunnel và game của phiên này. Nếu một tiến trình thoát, script dừng tiến trình còn lại. Mỗi lần chạy lại có URL mới. Ảnh cũ không còn dùng được sau khi dừng.

### Tài khoản và avatar sau khi khởi động lại

| Lệnh | Nơi lưu tài khoản và avatar | Khi chạy lại |
|---|---|---|
| `make online` | Tự tạo `~/.local/share/masoi/internet.db` trong thư mục cá nhân Ubuntu | Đăng nhập bằng tài khoản cũ trên URL mới, avatar đã lưu vẫn còn |
| `make online-demo` | SQLite trong RAM, kể cả khi đã đặt `MASOI_DB` | Đăng ký lại tài khoản thử, 5 client tự động được tạo mới |

Phòng, ván và phiên đăng nhập chỉ tồn tại trong RAM. Tệp Internet tách biệt với `data/users.db` của localhost và LAN. `make clean` giữ nguyên tệp này. Nếu đã lưu tài khoản ở tệp khác, có thể chỉ định đường dẫn bằng `MASOI_DB="$HOME/masoi.db" make online`. Nếu đã đặt `MASOI_DB=:memory:` trong terminal, chạy `unset MASOI_DB` để dùng đường dẫn mặc định.

Để kiểm tra, chạy `make online`, đăng ký, đăng nhập, chọn và lưu avatar trong sảnh. Nhấn Ctrl+C, chạy lại cùng lệnh dưới cùng tài khoản Ubuntu rồi mở link mới và đăng nhập. Có thể chạy `make test-internet` để [kiểm thử hai chế độ](../tests/test_online_storage.py) bằng dữ liệu tạm trên loopback.

### Các lệnh thủ công

Các lệnh `online` và `online-demo` tự thực hiện các bước mở tunnel và khởi động server ở mục 2–3. Chỉ dùng quy trình thủ công dưới đây nếu cần tách hai terminal hoặc dùng tên miền riêng. Ở chế độ thủ công, cổng mặc định là 9180.

| Mục đích | Lệnh | Ai xử lý TLS |
|---|---|---|
| Demo với 2 người thật | `make demo-internet PUBLIC_HOST=...` | Cloudflare, cần tạo tunnel ở mục 2 |
| Chơi với quản trò và 5–10 người thật | `make run-internet PUBLIC_HOST=...` | Cloudflare, cần tạo tunnel ở mục 2 hoặc 5 |
| Kiểm tra OpenSSL trên C Server | `make run-tls TLS_CERT=... TLS_KEY=...` | C Server nhận trực tiếp HTTPS/WSS trên loopback, xem mục 6 |

```text
Máy A (Wi-Fi) ─┐
               ├─ HTTPS / WSS :443 ─ Cloudflare ─ đường hầm mã hóa ─ cloudflared trong WSL
Máy B (4G/5G) ─┘                                                        │
                                                        HTTP / WS 127.0.0.1:9180
                                                                        │
                                                   server C → poll() → phòng, ván, SQLite
```

**Lưu ý về quyền truy cập.** [Quick Tunnel](https://developers.cloudflare.com/tunnel/get-started/quick-tunnels/) tạo địa chỉ tạm thời, không cần mua tên miền hay tạo tài khoản Cloudflare. Mọi người biết URL đều vào được trang và có thể đăng ký. Mã phòng hiện xuất hiện trong sảnh. Chỉ gửi cho nhóm thử, dùng mật khẩu riêng cho bài tập và dừng tunnel khi xong. Cloudflare xử lý TLS và có thể đọc nội dung tại điểm kết thúc TLS. Chặng cuối HTTP/WS chỉ ở trên loopback của WSL.

## 1. Build và test trên Windows 11 + Ubuntu WSL 2

Mở PowerShell trong Windows Terminal. Kiểm tra Ubuntu ở cột VERSION là 2.

```powershell
wsl.exe -l -v
wsl.exe -d Ubuntu-24.04
```

Trong Ubuntu, cài gói còn thiếu rồi build từ thư mục dự án. Nếu đã cài thư viện ở các giai đoạn trước, có thể bắt đầu từ `cd`.

```bash
sudo apt update
sudo apt install -y build-essential libssl-dev openssl libjansson-dev libsqlite3-dev libsodium-dev python3 ca-certificates curl qrencode
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make test-internet
make -j4 test
```

[Kiểm thử giai đoạn 9](../tests/test_internet.py) tạo khóa và chứng chỉ tạm, xác minh chứng chỉ, mở HTTPS và WSS thật trên loopback rồi mô phỏng header proxy. Sáu nhóm kiểm tra cấu hình, bắt tay TLS, HTTP, Origin, đăng nhập, chat, phân vai riêng của quản trò và 5 người chơi trên cả hai đường kết nối. Hai nhóm khác kiểm tra lưu tài khoản và avatar khi khởi động lại. Các bài test tự chọn cổng trống, không tạo tunnel hay thay đổi kho chứng chỉ của máy. `make -j4 test` gồm cả các giai đoạn trước.

## 2. Cài cloudflared và tạo liên kết HTTPS thủ công

Mở **terminal Ubuntu thứ nhất**. Cài `cloudflared` một lần theo [kho gói Cloudflare](https://pkg.cloudflare.com/). Dùng cùng môi trường Ubuntu với C Server để hai tiến trình dùng chung loopback. Không cần cài thêm dịch vụ trên Windows.

```bash
sudo mkdir -p --mode=0755 /usr/share/keyrings
curl -fsSL https://pkg.cloudflare.com/cloudflare-main.gpg | sudo tee /usr/share/keyrings/cloudflare-main.gpg >/dev/null
echo 'deb [signed-by=/usr/share/keyrings/cloudflare-main.gpg] https://pkg.cloudflare.com/cloudflared any main' | sudo tee /etc/apt/sources.list.d/cloudflared.list
sudo apt update
sudo apt install -y cloudflared
cloudflared --version
ss -ltn 'sport = :9180'
```

Nếu dùng `make online` hoặc `make online-demo`, đến đây đã cài xong. Quay lại phần khởi động bằng một lệnh ở đầu tài liệu.

Chỉ tiếp tục khi kết quả `ss` không có dòng `LISTEN` ở cổng này. Nếu cổng bận, chọn cổng trống khác, chẳng hạn 9181, thay vào URL tunnel và thêm `PORT=9181` vào lệnh chạy server. Tránh đưa nhầm dịch vụ khác ra Internet.

```bash
cloudflared tunnel --url http://127.0.0.1:9180
```

Giữ terminal này mở. Tìm dòng `https://...trycloudflare.com`. Ví dụ, nếu URL là `https://ten-mau.trycloudflare.com` thì `PUBLIC_HOST` chỉ là `ten-mau.trycloudflare.com`. Chưa chia sẻ URL khi server chưa khởi động. Trước bước 3, mở link có thể gặp 502 vì chưa có server nhận kết nối.

**Firewall.** Giữ Windows Defender Firewall hoạt động. Không dùng `lan.ps1`, `portproxy`, DMZ hay mở inbound 9180. `cloudflared` chủ động kết nối ra ngoài. Nếu mạng trường chặn tunnel, nhờ quản trị viên kiểm tra [yêu cầu kết nối đi của Cloudflare](https://developers.cloudflare.com/cloudflare-one/networks/connectors/cloudflare-tunnel/configure-tunnels/tunnel-with-firewall/), gồm cổng 7844 UDP cho QUIC hoặc TCP cho HTTP/2. Cần DNS và HTTPS đi ra cho cài đặt và tạo URL.

## 3. Chạy server trong terminal Ubuntu thứ hai

Thay tên miền ở lệnh `export` bằng tên vừa nhận. Không thêm giao thức, đường dẫn, số cổng hoặc dấu gạch chéo.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
export PUBLIC_HOST=ten-mau.trycloudflare.com
make demo-internet
```

Chờ dòng **5 client đang chờ**. Bản demo chạy nhanh, 5 client Python tự vào phòng đầu tiên và thử bỏ phiếu. Server C vẫn phân vai, xét luật, chuyển pha và xác định đội thắng. Một người làm quản trò, người ở mạng khác vào ghế thứ 6.

Nếu đã có đủ người, chọn **một** trong hai lệnh dưới đây thay cho demo ngay từ đầu. Lệnh đầu mặc định dùng SQLite trong RAM khi chưa đặt `MASOI_DB`. Lệnh thứ hai lưu riêng tài khoản và avatar trong thư mục cá nhân Ubuntu. Phòng và ván nằm trong RAM ở cả hai cách.

```bash
make run-internet
```

```bash
mkdir -p "$HOME/.local/share/masoi"
MASOI_DB="$HOME/.local/share/masoi/internet.db" make run-internet
```

Server in `Listening on 127.0.0.1:9180` và URL HTTPS. Trong chế độ này, mở `http://localhost:9180` trả 403 là đúng. Trình duyệt phải đi qua URL công khai. Trang đăng nhập tự chọn `wss://<tên-miền>/ws`. Không có thao tác sửa địa chỉ trong JavaScript.

## 4. Kiểm tra đường truyền và chơi từ hai mạng

1. Dùng terminal Ubuntu thứ ba để kiểm tra URL công khai thật. Thay tên miền mẫu trong lệnh dưới. Công cụ xác minh chứng chỉ, tải trang, kiểm tra HTTP 101, bản tin `hello` và phản hồi chưa đăng nhập của `auth.me`. Không gửi mật khẩu. Chỉ chạy khi bạn đã tự bật tunnel cho dự án.

   ```bash
   cd /mnt/d/2026.1/BTL_TH_LTM
   make check-internet PUBLIC_HOST=ten-mau.trycloudflare.com
   ```

   Kết quả mong đợi có hai dòng `HTTPS OK` và `WSS OK`. Lệnh này cần truy cập Internet và không chạy trong `make test`. Kiểm tra từ máy chủ chưa thay thế bước thử trên mạng thứ hai.

2. Trên Windows, mở URL HTTPS trong Edge hoặc Chrome. Nhấn F12 → Network → WS, tải lại trang, chọn `/ws`. Kiểm tra URL bắt đầu bằng `wss://`, trạng thái 101 và bản tin `hello`. Đăng ký tài khoản thử, đăng nhập, tạo phòng.
3. Trên điện thoại, tắt Wi-Fi để dùng 4G/5G. Mở **cùng URL HTTPS**, dùng tài khoản khác, vào phòng trước khi quản trò bắt đầu. Có thể thay điện thoại bằng máy tính ở một mạng khác. Đăng nhập cùng tài khoản sẽ thu hồi phiên cũ.
4. Gửi chat từ hai phía, kiểm tra danh sách và số ghế. Bắt đầu ván sau khi đủ 5–10 người chơi ngoài quản trò. Kiểm tra vai bí mật, đồng hồ, đêm, thảo luận và bỏ phiếu. Thử ngắt mạng ngắn rồi bật lại khi ván còn chạy, giữ nguyên tab và kiểm tra chức năng nối lại.
5. Kết thúc bằng Ctrl+C ở terminal **tunnel trước**, sau đó Ctrl+C ở server. Khi tạo Quick Tunnel mới, cập nhật `PUBLIC_HOST` và gửi lại URL cho cả nhóm. Dừng server làm mất tài khoản demo và ván đang chơi.

## 5. Dùng tên miền cố định cho nhiều buổi

Nếu có tên miền quản lý trên Cloudflare, làm theo [hướng dẫn tạo tunnel](https://developers.cloudflare.com/tunnel/get-started/). Chạy connector trong cùng Ubuntu WSL. Tạo **Published application** cho ví dụ `game.example.org`, service HTTP tại `127.0.0.1:9180`. Giữ nguyên Host của trình duyệt, không đặt HTTP Host Header thành localhost. Bật [WebSockets](https://developers.cloudflare.com/network/websockets/) trên miền. Chuyển HTTP công khai sang HTTPS tại Cloudflare. Nếu cần giới hạn thành viên, cấu hình Cloudflare Access cho nhóm trước khi chia sẻ. Khi có lớp đăng nhập Access, kiểm tra bằng trình duyệt đã xác thực thay cho `make check-internet`.

Chạy `make run-internet PUBLIC_HOST=game.example.org` với tên miền thực. Không đưa token tunnel, khóa TLS hay tệp SQLite vào Git. Nếu connector chạy dưới dạng dịch vụ, tắt route hoặc dừng đúng dịch vụ khi kết thúc buổi chơi. Chỉ trỏ tunnel vào cổng riêng của dự án.

## 6. Kiểm tra TLS trực tiếp trên C Server

Chế độ độc lập này phục vụ HTTPS và WSS trên `127.0.0.1:8443` bằng OpenSSL từ TLS 1.2. Có thể dùng để trình bày phần lập trình mạng mà không cần Internet. Nó không tự cấp DNS hay đưa máy WSL qua NAT. Tạo chứng chỉ thử trong thư mục riêng của Ubuntu và dùng `curl` với đúng tệp chứng chỉ. Không cài chứng chỉ này vào hệ thống.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
umask 077
tlsdir=$(mktemp -d)
openssl req -x509 -newkey rsa:2048 -noenc -days 1 -subj /CN=localhost \
  -addext subjectAltName=DNS:localhost -keyout "$tlsdir/key.pem" -out "$tlsdir/cert.pem"
echo "$tlsdir"
make run-tls PUBLIC_HOST=localhost TLS_CERT="$tlsdir/cert.pem" TLS_KEY="$tlsdir/key.pem"
```

Ở terminal Ubuntu khác, gán `tlsdir` theo đường dẫn vừa in. Thay `/tmp/tmp.XXXXXXXXXX` bằng đường dẫn đó.

```bash
tlsdir=/tmp/tmp.XXXXXXXXXX
curl -4 --cacert "$tlsdir/cert.pem" -sS -o /dev/null -w '%{http_code}\n' https://localhost:8443/
```

Mong đợi 200. Để thử WSS tự động với xác minh chứng chỉ, dùng `make test-internet`. Khi có sẵn chứng chỉ hợp lệ và khóa PEM tương ứng, thay `TLS_CERT` bằng đường dẫn chuỗi chứng chỉ và `TLS_KEY` bằng đường dẫn khóa riêng không yêu cầu nhập mật khẩu. `PUBLIC_HOST` phải khớp tên trên chứng chỉ. Dừng bằng Ctrl+C và xóa đúng hai tệp thử khi không cần nữa.

### Kiểm tra từ Windows qua localhost

Trong terminal Ubuntu đã chạy `curl`, chép chứng chỉ công khai bằng `cp "$tlsdir/cert.pem" /mnt/d/2026.1/BTL_TH_LTM/build/localhost.pem`. Giữ khóa `key.pem` ở Ubuntu. Mở PowerShell trên máy chủ và dùng [localhost của WSL](https://learn.microsoft.com/en-us/windows/wsl/networking).

```powershell
Set-Location 'D:\2026.1\BTL_TH_LTM'
curl.exe -4 --noproxy localhost --cacert build/localhost.pem -sS -o NUL -w "HTTP %{http_code}\n" https://localhost:8443/
curl.exe --version
```

Nếu dòng `Protocols` có `wss`, kiểm tra thêm lệnh dưới. Khi thấy `101 Switching Protocols` và `hello`, nhấn Ctrl+C. Kết nối WebSocket có thể tiếp tục mở sau bản tin đầu tiên.

```powershell
curl.exe -4 --noproxy localhost --cacert build/localhost.pem -i -N -H "Origin: https://localhost:8443" wss://localhost:8443/ws
```

## 7. Chẩn đoán nhanh

| Hiện tượng | Cách kiểm tra |
|---|---|
| 502 hoặc không tới được game | Dùng `ss -ltn 'sport = :9180'`. Kiểm tra hai terminal cùng Ubuntu và cùng cổng. URL nội bộ của `--tunnel` phải dùng `http://127.0.0.1`. |
| 403 | Kiểm tra tên miền của phiên hiện tại, Host và [X-Forwarded-Proto](https://developers.cloudflare.com/fundamentals/reference/http-headers/#x-forwarded-proto) bằng `https`. Origin của WS phải là `https://` kèm đúng tên miền. Không tự thêm header vào trình duyệt. |
| Trang hiện nhưng không kết nối | Kiểm tra Network → WS và cấu hình [proxy](https://developers.cloudflare.com/tunnel/advanced/origin-parameters/). Tránh ghi đè Host, chặn Upgrade hoặc dùng lại URL cũ. `/test.html` và lệnh echo bị tắt trong hai chế độ mới. |
| Cảnh báo chứng chỉ | Dừng đăng nhập. Kiểm tra đồng hồ, tên miền, chuỗi chứng chỉ và URL. Chứng chỉ tự ký ở mục 6 chỉ dùng với client thử đã chỉ định đúng tệp CA. |
| Mất kết nối khi máy chủ ngủ | Giữ máy chủ thức, còn mạng và cả hai tiến trình đang chạy. Nếu server khởi động lại, tạo phòng mới. |
| URL công khai không mở được từ 4G/5G | Thử `make check-internet` và kiểm tra log connector. Phân biệt lỗi DNS, lỗi kết nối ra ngoài và giới hạn mạng. Quick Tunnel chỉ phục vụ thử nghiệm. |
