# Ma Sói trực tuyến — IT4062

Trò chơi suy luận trên trình duyệt cho **5–10 người chơi và một quản trò**. Máy chủ C xử lý kết nối TCP bằng `poll()` và I/O không chặn, đồng thời quản lý luật chơi, đồng hồ và thông tin bí mật của từng phòng.

[Chạy thử](#chay-thu) · [Cài đặt](#cai-dat) · [Luật chơi](#luat-choi) · [Kiểm thử](#kiem-thu) · [Báo cáo Word](docs/Bao-cao-IT4062.docx)

<a id="chay-thu"></a>
## Chạy thử bằng hai tab

Sau khi [cài các thư viện](#cai-dat), mở Ubuntu trên WSL 2 tại thư mục gốc dự án và chạy:

```bash
make demo-interactions PORT=9090
```

1. Chờ sáu client mẫu sẵn sàng. Mở [localhost:9090](http://localhost:9090/) ở hai tab, đăng ký và đăng nhập hai tài khoản khác nhau.
2. Tab A tạo phòng. Chờ sáu ghế đầu có người rồi dùng tab B tham gia ghế 07.
3. A đặt thời gian thảo luận là 30 giây, lưu và bắt đầu. B bỏ qua hành động đêm. Khi thấy **5/6 đồng ý**, B nhấn **Bỏ qua thảo luận** để chuyển ngay sang bỏ phiếu.
4. Sau khi các client mẫu loại ghế 07, B thử chat riêng và mở nhật ký. A không nhận được tin của kênh người chết.

Nhấn Ctrl+C để dừng. Demo lưu dữ liệu trong RAM. Để chơi với bạn bè qua Internet, xem [hướng dẫn chạy online](#online).

![Bàn chơi ban ngày với bảy người, ghi chú trên ghế 01 và năm trong sáu lượt đồng ý cần thiết](docs/images/thao-luan.png)

## 1. Giới thiệu đề tài

Bài tập lớn cuối kỳ môn **Lập trình mạng IT4062** tập trung vào hai bài toán. Máy chủ phải phục vụ nhiều phòng cùng lúc mà vẫn chuyển pha đúng hạn. Trong cùng một phòng, mỗi kết nối chỉ được nhận thông tin mà vai của mình có quyền xem.

## 2. Thông tin sinh viên

| Họ và tên | MSSV | Lớp | Giảng viên |
|---|---|---|---|
| | | | |

## 3. Tính năng chính

- **Tài khoản và sảnh** — Đăng ký, đăng nhập, chọn avatar, tạo phòng, mời bạn và tham gia bằng mã phòng.
- **Quản trò** — Quản lý ghế trước ván, cấu hình thời lượng, công khai vai khi chết, chat người chết và bỏ qua thảo luận. Quản trò chỉ quan sát thông tin công khai khi chơi.
- **Trong ván** — Phân vai bí mật, hành động ban đêm, đồng hồ từng pha, chat theo quyền, bỏ phiếu công khai và nhật ký. Ghi chú trên avatar chỉ hiện trong tab của người tạo.
- **Mất kết nối** — Giữ ghế và lựa chọn đã xác nhận. Tab tự thử nối lại bằng vé dùng một lần trong thời hạn 120 giây khi ván còn tồn tại.

## 4. Hình ảnh giao diện

Ảnh chụp từ các phiên Chrome thử nghiệm của phiên bản 10.3. Chọn ảnh để xem kích thước gốc.

| Ban đêm | Sau khi bị loại |
|---|---|
| [![Hai Sói chia phiếu cho ghế 01 và 02](docs/images/bay-soi.png)](docs/images/bay-soi.png) | [![Người đã chết chuyển giữa chat làng và kênh riêng](docs/images/chat-nguoi-chet.png)](docs/images/chat-nguoi-chet.png) |
| Hai Sói thấy cảnh báo khi đang hòa phiếu. | Người chết đọc được chat làng và nhắn riêng với nhau. |

[Ảnh giao diện ở chiều rộng 390 px](docs/images/di-dong.png)

## 5. Công nghệ sử dụng

| Thành phần | Công nghệ |
|---|---|
| Máy chủ | C11, TCP socket, `poll()`, non-blocking I/O, pthread, eventfd |
| Giao thức | HTTP/1.1, WebSocket, JSON với Jansson, TLS với OpenSSL |
| Tài khoản | SQLite, Argon2id qua libsodium |
| Giao diện | HTML, CSS, JavaScript, SVG |
| Môi trường | Windows 11, Ubuntu 24.04 trên WSL 2, GCC, Make, Git |
| Công cụ hỗ trợ | Python cho kiểm thử và khởi động demo, cloudflared và qrencode cho chế độ Internet |

## 6. Kiến trúc hệ thống

```mermaid
flowchart LR
    B[Trình duyệt] <-->|HTTP và WebSocket| N["Máy chủ C · poll()"]
    N <--> P[Kiểm tra lệnh JSON]
    P <--> G[Phòng, luật và đồng hồ]
    P -->|Hàng đợi| A[Luồng tài khoản]
    A <-->|Truy vấn| D[(SQLite)]
    A -->|eventfd| N
```

Trình duyệt tải trang rồi nâng cấp kết nối tại `/ws`. Luồng mạng đọc và ghi từng phần, xử lý lệnh và theo dõi thời hạn của từng phòng. Luồng tài khoản xử lý SQLite và băm mật khẩu để các kết nối khác tiếp tục được phục vụ.

Máy chủ lấy danh tính từ phiên, kiểm tra `gameId` và `phaseId` để loại lệnh trễ, rồi tạo `game.state` riêng cho từng người. Khi công khai phiếu, máy chủ gửi `game.votes` cho cả phòng.

## 7. Cấu trúc thư mục

```text
server/
  net/       TCP, poll(), HTTP, TLS và WebSocket
  protocol/  Phân tích và điều phối lệnh JSON
  auth/      Tài khoản, mật khẩu và luồng xử lý SQLite
  room/      Phòng, chat và vé nối lại
  game/      Luật, pha, kỹ năng, phiếu và trạng thái theo người xem
web/         Giao diện và tài nguyên đồ họa
scripts/     Khởi động Internet và cấu hình LAN
tests/       Kiểm thử C, client Python, demo và đo tải
docs/        Báo cáo, kiến trúc, hướng dẫn và ảnh giao diện
Makefile     Các lệnh biên dịch, chạy và kiểm thử
```

<a id="luat-choi"></a>
## 8. Luật chơi và vai trò

Phòng 5–6 người có một Sói, phòng 7–10 người có hai Sói. Mỗi ván có một Tiên Tri, một Phù Thủy và một Bảo Vệ. Các ghế còn lại là Dân Làng. Quản trò không chiếm ghế và không bỏ phiếu.

| Vai | Quyền và giới hạn |
|---|---|
| Ma Sói | Chọn một người còn sống ngoài bầy. Khi hòa, máy chủ chọn ngẫu nhiên một trong các mục tiêu dẫn đầu. Nếu không có phiếu thì không ai bị cắn. |
| Dân Làng | Thảo luận, đối chiếu lời khai và bỏ phiếu. |
| Tiên Tri | Soi một người khác mỗi đêm và nhận kết quả riêng. |
| Phù Thủy | Có một bình cứu và một bình độc cho cả ván. Dùng tối đa một bình mỗi đêm. |
| Bảo Vệ | Chặn cú cắn, được tự bảo vệ và không chọn cùng mục tiêu hai đêm liên tiếp. |

**Ví dụ hòa phiếu ban đêm.** Nếu hai Sói lần lượt chọn ghế 03 và 06, mỗi ghế có 50% cơ hội trở thành mục tiêu. Máy chủ chỉ chọn một lần khi hết giờ. Nếu Bảo Vệ chặn đúng mục tiêu hoặc Phù Thủy cứu người đó, Sói không chuyển sang cắn ghế còn lại.

**Một vòng mặc định** đi qua đêm (30 giây), lượt Phù Thủy (12 giây), bình minh (4 giây), thảo luận (60 giây), bỏ phiếu (30 giây) và tổng kết (4 giây).

| Biểu quyết | Điều kiện | Ví dụ với 7 người sống |
|---|---|---|
| Bỏ qua thảo luận | 75% người sống, làm tròn lên. Đủ ngưỡng thì mở bỏ phiếu ngay. | Cần 6 người đồng ý. |
| Treo cổ | Dẫn đầu duy nhất khi hết giờ và đạt một nửa số người sống làm tròn xuống, tối thiểu 2 phiếu. | 3–2 loại người dẫn đầu. 2–1 và 3–3 không loại ai. |

Người sống mất mạng vẫn tính vào cả hai ngưỡng. Người chơi có thể đổi hoặc rút phiếu trước hạn. Máy chủ xét kết quả sau đêm và sau bỏ phiếu. Phe Làng thắng khi hết Sói và còn người sống. Sói thắng khi số Sói sống bằng hoặc vượt số người phe Làng còn sống. Không còn ai sống thì hòa.

<a id="cai-dat"></a>
## 9. Cài đặt

Chạy trong Ubuntu 24.04 trên WSL 2. Nếu đã có mã nguồn, bỏ qua hai lệnh cuối và mở thư mục chứa `Makefile`.

```bash
sudo apt update
sudo apt install -y build-essential git python3 libssl-dev openssl libjansson-dev libsqlite3-dev libsodium-dev
git clone https://github.com/HaiDuong0219/BTL_TH_LTM.git
cd BTL_TH_LTM
```

Kho riêng tư yêu cầu tài khoản GitHub có quyền truy cập. Chế độ Internet cần thêm [cloudflared, qrencode và các gói hỗ trợ](docs/internet.md).

## 10. Biên dịch và chạy

### Trên máy cá nhân

```bash
make -j4
make run
```

Mở [localhost:8080](http://localhost:8080/) trên Windows. Dùng một tài khoản cho mỗi người. Cần một quản trò và ít nhất năm người chơi. Dừng bằng Ctrl+C trước khi đổi chế độ.

### Trong mạng LAN

```bash
make run-lan LAN_IP=192.168.1.25 PORT=9090
```

Thay IP ví dụ bằng IPv4 của máy Windows. Làm theo [hướng dẫn chuyển cổng WSL và Windows Firewall](docs/lan.md). Máy khác trong cùng mạng mở `http://192.168.1.25:9090/` với IP đã chọn.

<a id="online"></a>
### Qua Internet

```bash
make online
```

Chờ kiểm tra HTTPS và WSS thành công rồi chia sẻ liên kết hoặc mã QR với nhóm chơi. Giữ terminal mở. Mỗi lần khởi động có URL mới. Ai có URL đều có thể đăng ký.

| Chế độ | Tài khoản và avatar |
|---|---|
| `make run` và `make run-lan` | SQLite tại `data/users.db` |
| `make online` | SQLite tại `~/.local/share/masoi/internet.db` |
| `make online-demo` | SQLite trong RAM và năm client mẫu |

Phòng và ván chỉ tồn tại khi máy chủ đang chạy. Xem [cách thử bằng Wi-Fi và 4G/5G](docs/internet.md).

<a id="kiem-thu"></a>
## 11. Hướng dẫn kiểm thử

Các bài kiểm thử tự mở máy chủ tạm. Chạy từng lệnh từ thư mục gốc.

```bash
make -j4 test             # Toàn bộ kiểm thử chức năng
make -j4 test-interactions # Luật chơi, biểu quyết và quyền riêng tư
make test-load           # Đo tải riêng, ghi build/load.csv
```

[Hướng dẫn từng giai đoạn](docs/huong-dan-theo-giai-doan.md) có các kịch bản kiểm tra thủ công, chạy nhiều tab, thử mất kết nối và đọc mã nguồn.

## 12. Kết quả kiểm thử và đo tải

Bản mã nguồn [033d52b](https://github.com/HaiDuong0219/BTL_TH_LTM/tree/033d52ba321a9b2be7c39b96d95d005ed63df9aa) đạt **90/90 nhóm kiểm thử** trên WSL 2. Máy chủ và client đo tải chạy trên cùng máy qua `127.0.0.1`.

| Nhóm | Đạt |
|---|---:|
| Mạng, HTTP và WebSocket | 17/17 |
| Tài khoản và phòng | 16/16 |
| Vòng đời ván | 10/10 |
| Hành động đêm và biểu quyết | 29/29 |
| Avatar và tích hợp nhiều phòng | 7/7 |
| LAN và Internet | 11/11 |

| Lệnh | Kết nối | Phản hồi đã kiểm tra | Lệnh/giây | P95 (ms) | P99 (ms) |
|---|---:|---:|---:|---:|---:|
| echo | 1 | 30 | 9.797,5 | 0,146 | 0,169 |
| echo | 32 | 960 | 57.878,2 | 0,200 | 0,539 |
| echo | 64 | 1.920 | 62.690,6 | 0,340 | 0,374 |
| echo | 128 | 3.840 | 63.171,4 | 0,693 | 0,773 |
| state.get | 66 | 231.792 | 23.174,7 | 2,102 | 2,562 |

Với sáu phòng đầy, 66 kết nối hoàn thành 231.792 lệnh đồng bộ trong khoảng 10 giây. 95% số lệnh hoàn thành trong 2,102 ms hoặc ít hơn. Mốc 128 kết nối thuộc bài thử echo. Phép đo cục bộ chưa phản ánh độ trễ Internet hoặc thời gian trình duyệt vẽ giao diện.

## 13. Tài liệu kỹ thuật và báo cáo

- [Báo cáo cuối kỳ IT4062 đến giai đoạn 10.3 (Word)](docs/Bao-cao-IT4062.docx)
- [Số liệu đo tải phiên bản 10.3 (CSV)](docs/ket-qua-tai-10.3.csv)
- [Kiến trúc và luật chơi](docs/kien-truc.md)
- [Giao thức WebSocket và các lệnh JSON](docs/websocket.md)
- [Thực hành từ giai đoạn 1 đến 10.3](docs/huong-dan-theo-giai-doan.md)

## 14. Tài liệu tham khảo

- [Linux man-pages — poll(2)](https://man7.org/linux/man-pages/man2/poll.2.html)
- [RFC 6455 — The WebSocket Protocol](https://www.rfc-editor.org/rfc/rfc6455)
- [SQLite — Prepared Statement Object](https://www.sqlite.org/c3ref/stmt.html)
- [libsodium — Password hashing](https://doc.libsodium.org/password_hashing/default_phf)
