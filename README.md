# Ma Sói trực tuyến · IT4062

**Giai đoạn 10.3 · Tương tác trong ván.** Mỗi phòng có một quản trò và 5–10 người chơi. Người chơi chọn avatar ở sảnh trước khi vào phòng. Server C quản lý luật, pha và đồng hồ từng phòng qua TCP non-blocking, `poll()` và WebSocket. Hình vẽ SVG, CSS và JavaScript được phục vụ trực tiếp từ thư mục `web/`.

- [Chơi từ hai mạng, cấu hình Cloudflare Tunnel và kiểm tra TLS](docs/internet.md)
- [Chạy LAN, cấu hình firewall và kiểm tra từ máy khác](docs/lan.md)
- [Báo cáo cuối kỳ IT4062 đến giai đoạn 10.3 (Word)](docs/Bao-cao-IT4062.docx) và [số liệu đo tải đối chiếu ở giai đoạn 7](docs/ket-qua-tai.csv)
- [Build, chạy thử và kiểm tra ván](#thử-ván-trên-wsl-2)
- [Build, chạy và thử nhiều người trong phòng](#chạy-giai-đoạn-4-trên-wsl-2)
- [Build, chạy và kiểm tra tài khoản](#chạy-giai-đoạn-3-trên-wsl-2)
- [Build, chạy, kiểm thử TCP trên WSL 2](#chạy-giai-đoạn-1-trên-wsl-2)
- [Kiến trúc, vòng lặp poll(), luật chơi và bố cục web](docs/kien-truc.md)
- [Giao thức WebSocket v1, ví dụ JSON và kiểm thử](docs/websocket.md)

## Giai đoạn 10.3 · Thử với hai tab trên WSL 2

Không cần thêm thư viện nếu đã build giai đoạn 10.2. Từ Ubuntu 24.04 chạy lần lượt các lệnh dưới đây.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make -j4 test-interactions
make demo-interactions PORT=9090
```

Chờ 6 client mẫu sẵn sàng. Mở [localhost:9090](http://localhost:9090/) trên hai tab Windows, đăng ký và đăng nhập hai tài khoản thử khác nhau. Demo dùng SQLite trong RAM, không thay đổi tài khoản thật.

1. Tab A tạo phòng. Chờ đủ sáu người mẫu rồi cho tab B vào ghế 07. A mở **Cài đặt phòng**, giữ **Chat riêng người chết** và **Bỏ qua thảo luận** bật, chọn **Thảo luận** 30 giây để có thời gian thao tác. Giữ các pha khác ở thời lượng nhanh, lưu và bắt đầu ván.
2. B nhấn bút chì trên ghế 01 và chọn **Nghi là Sói**. Kiểm tra chỉ B thấy nhãn. Thử đổi hoặc xóa ghi chú. Ghi chú nằm trong bộ nhớ tab, mất khi tải lại trang hoặc rời ván.
3. B bỏ qua kỹ năng đêm. Sau khoảng 8 giây, năm ghế mẫu đồng ý bỏ qua thảo luận. Với 7 người sống cần 6 người, nên đồng hồ vẫn chạy khi hiển thị **5/6**. B nhấn **Bỏ qua thảo luận** để mở ngay pha bỏ phiếu. Server không tự bầu ai. Sáu client mẫu gửi phiếu riêng cho ghế 07.
4. Khi hết giờ, B bị loại. B chuyển giữa **Chat làng** chỉ đọc và **Người chết** để gửi tin. A không được nhận tin riêng. Nếu ván tiếp tục sau khi ghế 01 bị loại vào ngày thứ hai, người mẫu đã chết sẽ nhắn vào kênh riêng lúc sang đêm.
5. Mở **Nhật ký ván đấu** dưới các ghế. Đối chiếu đêm, bình minh, bỏ qua thảo luận và kết quả treo cổ với **Lịch sử bỏ phiếu**. Chơi lại khi tắt công khai vai để kiểm tra nhật ký ẩn vai. Thử tắt hai công tắc mới, kiểm tra không có nút bỏ qua hoặc kênh người chết.
6. Dừng demo bằng Ctrl+C. Dùng `make run PORT=9090` và cùng bảy người chơi thật để thử phối hợp Sói. Trong pha đêm, hai Sói chọn khác người, sau đó cùng chọn một người, thử hủy và **Ẩn vai**. Chỉ Sói sống thấy bảng mục tiêu. Có thể dùng `make online` để mời bạn bè qua Internet. Nếu server cũ đang chạy, dừng và chạy lại, sau đó tải lại trang.

`make -j4 test-interactions` chạy 38 nhóm kiểm thử luật ván, hành động đêm, biểu quyết và quyền riêng tư. `make -j4 test` chạy toàn bộ dự án. Các bài kiểm thử dùng server tạm và không cần mở demo trước.

| Người còn sống | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Đồng ý để bỏ qua thảo luận | 3 | 3 | 4 | 5 | 6 | 6 | 7 | 8 |

Ngưỡng này là 75% làm tròn lên, tính cả người sống mất mạng. Mỗi người sống được đồng ý hoặc hủy trước khi đủ ngưỡng. Ngưỡng treo cổ bên dưới vẫn giữ nguyên.

## Giai đoạn 10.1–10.2 · Phiếu công khai và luật phòng

Trong Ubuntu 24.04 trên WSL 2, dùng lại các thư viện đã cài ở giai đoạn 9.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make test-vote
make demo-vote PORT=9090
```

1. Mở [localhost:9090](http://localhost:9090/) trên hai tab Windows, mỗi tab dùng một tài khoản thử riêng. A tạo phòng, chờ 5 người chơi mẫu vào rồi cho B tham gia ghế 06. Demo dùng SQLite trong RAM.
2. A mở **Cài đặt phòng**, giữ các pha đầu ở chế độ nhanh, chọn **Bỏ phiếu** 30 giây và bấm **Lưu thiết lập**. B mở **Luật phòng** để kiểm tra giá trị mới. Chỉ quản trò ở phòng chờ được sửa.
3. A bắt đầu ván. B bỏ qua kỹ năng ban đêm. Sau khoảng 14 giây, kiểm tra hai tab đều thấy ghế 01 và 02 đang hòa 2–2. B chọn 01, đổi sang 02, thử chat, rồi **Rút phiếu**. Hai tab phải cùng chuyển từ 3–2 sang 2–3 và về 2–2.
4. Giữ hòa đến hết giờ để không ai bị loại, hoặc chọn lại 01 để loại ghế này với 3/3 phiếu cần thiết. Mở **Lịch sử bỏ phiếu** để đối chiếu lựa chọn cuối của từng ghế. Dừng ván thử và chơi lại khi tắt công khai vai để kiểm tra ghế bị loại chỉ lộ vai lúc ván phân thắng thua.
5. Nhấn Ctrl+C để dừng demo. Dùng `make -j4 test` để kiểm tra toàn bộ dự án. Chơi thật bằng `make run` hoặc `make online`. Nếu server cũ đang chạy, dừng và khởi động lại rồi tải lại trang.

Server chốt khi hết giờ. Ngưỡng là `max(2, floor(số người sống / 2))`. Người sống mất mạng vẫn được tính. Quản trò và người chết không được tính. Hòa cao nhất, thiếu phiếu hoặc không có phiếu đều chuyển sang đêm tiếp theo, trừ khi ván đã kết thúc. Lịch sử lưu tối đa 32 lượt gần nhất trong ván.

| Người còn sống | 3–5 | 6–7 | 8–9 | 10 |
|---|---:|---:|---:|---:|
| Số phiếu tối thiểu để loại người dẫn đầu duy nhất | 2 | 3 | 4 | 5 |

| Cài đặt phòng | Mặc định khi chơi thật | Các giá trị cho phép |
|---|---:|---|
| Công khai vai khi chết | Bật | Bật hoặc tắt, áp dụng cả đêm và ban ngày |
| Chat riêng người chết | Bật | Chỉ người chết cùng ván có thể gửi và đọc, đóng khi có kết quả |
| Bỏ qua thảo luận | Bật | Bật hoặc tắt, cần 75% người sống đồng ý |
| Đêm | 30 giây | 15, 30, 45, 60 |
| Phù Thủy | 12 giây | 10, 12, 15, 20 |
| Thảo luận | 60 giây | 30, 60, 90, 120 |
| Bỏ phiếu | 30 giây | 15, 30, 45, 60 |

Phòng giữ thiết lập qua các ván cho đến khi đóng. Chế độ thử nhanh có thêm lựa chọn 5, 2, 6 và 3 giây tương ứng. Mọi ván đều bỏ phiếu công khai. Khi có kết quả thắng thua, server công khai toàn bộ vai.

## Giai đoạn 9 · Chơi qua Internet

Trong Ubuntu WSL 2, chạy một lệnh từ bất kỳ thư mục nào trên máy hiện tại.

```bash
make -C /mnt/d/2026.1/BTL_TH_LTM online
```

Trong thư mục dự án, dùng **`make online`** cho 1 quản trò và 5–10 người chơi hoặc **`make online-demo`** để có sẵn 5 client tự động. Make build server C khi cần. [Script khởi động](scripts/online.py) chọn cổng trống, mở Cloudflare Quick Tunnel, khởi động game, kiểm tra HTTPS/WSS và in link cùng mã QR. Dùng điện thoại quét QR hoặc chia sẻ ảnh PNG ở đường dẫn vừa in. Giữ terminal mở, nhấn **Ctrl+C** để dừng phiên.

**`make online`** lưu tài khoản và avatar vào `~/.local/share/masoi/internet.db` trong Ubuntu. Khi khởi động lại, mở link mới và đăng nhập bằng tài khoản cũ. **`make online-demo`** dùng SQLite trong RAM và xóa dữ liệu demo khi dừng. Phòng và ván đều nằm trong RAM ở cả hai chế độ.

Ai có URL đều có thể đăng ký. Mỗi phiên có link riêng. Xem [cách cài công cụ trên máy mới, cấu hình và chơi từ hai mạng](docs/internet.md). `make test-internet` kiểm tra cục bộ, bao gồm khởi động lại và kiểm tra avatar.

## Giai đoạn 8 · Nhiều máy chơi trên LAN

[Xem hướng dẫn LAN đầy đủ](docs/lan.md). Server giữ mặc định localhost. Hai lệnh dưới đây dùng IPv4 Wi-Fi hoặc Ethernet của Windows làm địa chỉ quảng bá. Thay `192.168.1.25` bằng IP thật. Dùng tài khoản thử trên mạng riêng tin cậy vì HTTP và WS chưa có TLS.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make test-lan
make demo-lan LAN_IP=192.168.1.25 PORT=9090
```

Để chơi với 5–10 người thật, chạy `make run-lan LAN_IP=192.168.1.25 PORT=9090` thay cho demo. Với WSL 2 NAT, mở PowerShell quản trị trên máy chủ, thay IP giống bên trên rồi kiểm tra cấu hình.

```powershell
Set-Location 'D:\2026.1\BTL_TH_LTM'
$ip = '192.168.1.25'
.\scripts\lan.ps1 -Action Check -LanIP $ip -Port 9090
.\scripts\lan.ps1 -Action Enable -LanIP $ip -Port 9090
```

Máy chủ mở `http://localhost:9090/`. Máy khác cùng mạng mở `http://192.168.1.25:9090/` với IP đã thay. Đăng nhập bằng tài khoản khác nhau và tham gia cùng phòng. Sau khi chơi, chạy `.\scripts\lan.ps1 -Action Disable -LanIP $ip -Port 9090` bằng PowerShell quản trị rồi dừng server bằng Ctrl+C.

## Thử ván trên WSL 2

Trong PowerShell chạy `wsl.exe -d Ubuntu-24.04` hoặc mở terminal Ubuntu trong VS Code. Bản này dùng lại thư viện giai đoạn 3. Trên Ubuntu mới, chạy `sudo apt update` và `sudo apt install build-essential libssl-dev libjansson-dev libsqlite3-dev libsodium-dev python3`.

### Giai đoạn 7 · Kiểm thử và khôi phục ván

Trong Ubuntu WSL 2, chạy các lệnh sau từ thư mục dự án. Các bài test tự mở server trên cổng trống. SQLite của bài test nằm trong RAM hoặc thư mục tạm, tách khỏi `data/users.db`.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make clean
make -j4
make -j4 test
make test-load
```

- `make test-integration` chạy riêng [hai phòng đầy](tests/test_integration.py) với 22 thành viên. Kiểm tra cách ly chat, giữ lựa chọn của Bảo Vệ sau TCP RST, khôi phục cả 11 vị trí, từ chối vé sai ván và thu hồi vé khi đăng xuất hoặc hủy ván.
- `make test-net` kiểm tra thêm ghi thiếu, timeout Ping/Pong, hạn vé và thời điểm giải phóng phòng trống bằng đồng hồ giả lập. Bộ test TCP còn kiểm tra kết nối thứ 129 bị đóng trong khi kết nối trước vẫn phản hồi.
- `make test-load` chạy [client đo tải cục bộ](tests/test_load.py) trên các server tạm riêng. Xem kết quả mới ở `build/load.csv`. Dùng `make test-load ROUNDS=60` để đổi số lượt tối thiểu trong khoảng 1–100. Giữ nguyên bản đo đối chiếu ở [docs/ket-qua-tai.csv](docs/ket-qua-tai.csv).
- `make run` chạy ứng dụng bình thường tại [localhost:8080](http://localhost:8080/). Ctrl+C dừng tiến trình.

#### Demo mất kết nối trực tiếp trên trình duyệt

```bash
make demo-reconnect PORT=9090
```

1. Chờ **5 client đang chờ**. Mở [localhost:9090](http://localhost:9090/), đăng ký tài khoản thử, đăng nhập, tạo phòng và ghi nhớ mã phòng.
2. Bấm **Bắt đầu ván**. Giữ nguyên tab. Khi gửi trạng thái kế tiếp cho trình duyệt đã nhận vé, bản demo mô phỏng một lỗi ghi `EPIPE`. Terminal in `DEMO: simulated one disconnected WebSocket (EPIPE)`.
3. Theo dõi thông báo mất kết nối. Tab tự mở lại WebSocket, trở về cùng phòng, giữ quyền quản trò và hiển thị pha hiện tại. Không nhập lại mật khẩu. Có thể mở thêm tab người chơi trước khi bắt đầu để quan sát.
4. Thử F5 khi ván còn chạy. Vé chỉ nằm trong RAM của tab, nên cần đăng nhập lại đúng tài khoản. Dùng Ctrl+C để dừng và chạy lại lệnh demo nếu muốn lặp lại lỗi giả lập. Tài khoản demo mất khi dừng.

Chỉ bản `build/server_disconnect` liên kết với [mã giả lập lỗi](tests/disconnect.c). Bản `build/server` dùng cho `make run` không chứa đoạn giả lập này.

Trong ván, server giữ vé một lần tối đa 120 giây sau khi phát hiện ngắt. Tab thử lại tối đa 8 lần với khoảng chờ 1, 2, 4, 8, 8, 8, 8, 8 giây. Khi hết lượt tự nối, dùng **Kết nối lại**. Khi vé hết hạn, đăng nhập lại nếu ván vẫn còn. Chat cũ và nội dung chưa gửi không được phục hồi. Mất mạng ở phòng chờ trả ghế ngay. Nếu quản trò mất mạng ở phòng chờ thì phòng đóng. Khởi động lại server sẽ mất các ván trong RAM.

#### Kết quả đo tải tham chiếu

Thử trên Ubuntu 24.04.5 LTS trong WSL 2, Intel Core i5-11400H, GCC 13.3.0 `-O2` và Python 3.12.3. Mỗi lượt gửi một lệnh cho mỗi socket rồi đọc đủ kết quả. Bỏ lượt đầu để làm nóng. Độ trễ tính từ khi client gửi đến khi đã đọc và kiểm tra phản hồi. P95 là ngưỡng bao phủ ít nhất 95% mẫu. Thông lượng gồm cả thời gian tạo frame trên client.

| Lệnh | Kết nối | Lượt | Số lệnh đã kiểm tra | Lệnh/giây | P95 (ms) |
|---|---:|---:|---:|---:|---:|
| echo | 1 | 30 | 30 | 10.583,2 | 0,120 |
| echo | 32 | 30 | 960 | 55.962,3 | 0,184 |
| echo | 64 | 30 | 1.920 | 56.287,4 | 0,368 |
| echo | 128 | 30 | 3.840 | 55.783,4 | 0,820 |
| state.get | 66 | 3.819 | 252.054 | 25.202,5 | 1,921 |

`echo` đo các đợt ngắn dưới 0,1 giây. `state.get` chạy tối thiểu 10 giây với 6 phòng đầy trong pha đêm đầu, mỗi lệnh cần cả `ok` và `game.state` đúng người. Số liệu đo trên loopback, không gồm đăng nhập, bắt tay hay vẽ giao diện. 128 là giới hạn socket cấu hình cho toàn server, gồm cả HTTP. Cần đo riêng khi thử trên nhiều máy.

Để lặp lại kiểm tra bộ nhớ, chạy lệnh dưới đây. Hãy build sạch lại sau khi đổi cờ GCC.

```bash
make clean
make -j4 test CFLAGS="-std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-pie" LDFLAGS="-fsanitize=address,undefined -no-pie"
make clean
make -j4
```

### Giai đoạn 6 · Chạy giao diện và kiểm tra avatar

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make run
```

Mở [Ma Sói trên Windows](http://localhost:8080/). Đợi **Đã kết nối**, đăng ký và đăng nhập. Bấm **Cách chơi** để xem năm vai. Trong sảnh, bấm hình đại diện cạnh tên, chọn một trong 10 hình rồi bấm **Lưu avatar**. Thử đăng xuất, khởi động lại server bằng Ctrl+C rồi `make run` và đăng nhập lại. Avatar phải giữ nguyên. Server tự tạo bảng `avatars` trong `data/users.db` và giữ nguyên các tài khoản cũ.

Để thử một ván với hai tab, dừng server bằng Ctrl+C và chạy `make demo-vote PORT=9090`. Dùng [bản demo](http://localhost:9090/) cho cả hai tab. Tài khoản và avatar của bản demo chỉ nằm trong RAM.

| Thao tác | Kết quả cần thấy |
|---|---|
| Đăng ký hai tài khoản, chọn hai avatar khác nhau. A tạo phòng, B tham gia khi năm client mẫu đã vào. | A là quản trò. Cả hai thấy 6/10 ghế, thấy cùng avatar của B và thấy avatar cạnh tin nhắn khi chat. Chỉ đổi được avatar ở sảnh. |
| A bấm **Bắt đầu ván**. B thử **Ẩn vai** và **Xem vai**. | A chỉ quan sát. Chỉ B thấy thẻ vai riêng của B. Đêm có trăng, bình minh đổi màu nền, ban ngày có mặt trời. Đồng hồ đổi màu trong 5 giây cuối. |
| Ở tab B, thử chiều rộng 390 px trong DevTools, bấm **Trò chuyện** rồi **Về bàn**. | Ghế xếp ba cột, chat nằm dưới bàn, có thể trở về phần đồng hồ và chọn mục tiêu. Ở màn hình rộng, ghế xếp năm cột và chat bên phải. |
| Chờ lượt bỏ phiếu, chọn một ghế khác còn sống rồi đợi kết thúc ván. | Ghế được chọn có dấu tích. Người đã chết có nhãn và avatar xám. Kết quả công bố vai rồi phòng trở lại trạng thái chờ. |

Chạy `make test-ui` để kiểm tra [dữ liệu avatar qua WebSocket và SQLite](tests/test_avatar.py), `make test-ws` để kiểm tra các tệp web qua HTTP và giao thức WebSocket, hoặc `make -j4 test` để chạy toàn bộ. Phần hình ảnh cần kiểm tra thủ công theo bảng trên. Khi sửa HTML, CSS, JS hay SVG, khởi động lại server và tải lại trang vì server đọc các tệp vào bộ nhớ lúc khởi động.

### Giai đoạn 5.4 · Thử bỏ phiếu với hai tab

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make demo-vote PORT=9090
```

1. Chờ terminal báo **5 client đang chờ** rồi mở [http://localhost:9090/](http://localhost:9090/) trên Windows. Demo dùng SQLite trong RAM, chỉ dùng tài khoản thử.
2. **Tab A** đăng ký, đăng nhập và chọn **Tạo phòng**. Năm client tự vào phòng đầu tiên. **Tab B** đăng ký bằng tên khác, đăng nhập và bấm **Tham gia**. Khi đủ 6/10 ghế, A bấm **Bắt đầu ván**.
3. Bỏ qua kỹ năng đêm và chờ khoảng 14 giây tới pha **Bỏ phiếu**. Bốn client mẫu chia phiếu 2–2 vào ghế 01 và 02. Nếu B không bỏ phiếu thì không ai bị loại. Nếu B chọn một trong hai ghế này, ghế đó nhận 3 phiếu và bị loại. Cả phòng thấy ghế bỏ phiếu, tổng số phiếu và ngưỡng trước khi chốt. Quản trò chỉ quan sát.
4. Từ ngày thứ hai, các client mẫu chọn ghế còn sống có số nhỏ nhất, trừ người ngồi ghế đó. Xem tổng kết trong chat và trạng thái từng ghế. Demo chỉ gửi lệnh WebSocket. Server C tự phân vai, đếm phiếu và xét kết quả.
5. Khi thắng hoặc hòa ván, mọi thành viên thấy kết quả và bảng vai. Sau 6 giây ở chế độ nhanh hoặc 15 giây ở chế độ chuẩn, phòng tự về trạng thái chờ. Nếu quản trò vẫn mất kết nối khi hết thời gian này, phòng đóng. Nhấn Ctrl+C để dừng demo.

**Để có thêm thời gian đổi và rút phiếu**, dừng demo rồi chạy `MASOI_FAST=0 make demo-vote PORT=9090`. Khi đó pha bỏ phiếu kéo dài 30 giây thay vì 3 giây. Chọn ghế khác để đổi phiếu hoặc bấm **Rút phiếu** để bỏ lượt. Đăng nhập lại trong pha sẽ khôi phục lựa chọn.

**Chơi với người thật** bằng `make run` ở thư mục dự án, mở [http://localhost:8080/](http://localhost:8080/) từ Windows. Cần 5–10 người chơi ngoài quản trò. Mỗi tab đăng nhập một tài khoản khác nhau.

| Tình huống | Server xử lý |
|---|---|
| Một người duy nhất dẫn đầu và đạt ngưỡng | Loại khỏi ván, giữ ghế và quyền theo dõi. Không cần quá nửa số phiếu. |
| Hòa ở mức cao nhất, chưa đạt ngưỡng hoặc không có phiếu | Không loại ai. |
| Không còn người sống | Hòa ván. |
| Không còn Sói và còn người phe Làng | Phe Làng thắng. |
| Còn Sói và số Sói ít nhất bằng số người phe Làng còn sống | Phe Sói thắng. |

Server xét kết quả sau khi xử lý đồng thời các hành động đêm và sau khi kiểm phiếu. Không tính quản trò. Mất mạng không làm người chơi bị loại. Nếu mọi thành viên đều ngắt kết nối, server dọn phòng sau 120 giây hoặc khi hết thời gian hiển thị kết quả, tùy mốc nào tới trước.

### Giai đoạn 5.3 · Thử hành động đêm với hai tab

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make demo-night PORT=9090
```

1. Chờ terminal báo **6 client đang chờ**. Trên Windows mở [http://localhost:9090/](http://localhost:9090/). Dùng tài khoản thử vì kết nối cục bộ sử dụng HTTP và WS. Mọi tài khoản demo nằm trong RAM.
2. **Tab A** đăng ký, đăng nhập và tạo phòng. Sáu client mẫu tự tham gia phòng đầu tiên. **Tab B** đăng nhập tài khoản khác rồi tham gia trước khi A bấm **Bắt đầu ván**. Phòng có 7 người chơi, gồm 2 Sói.
3. Dùng B để chơi theo vai ngẫu nhiên trong bảng bên dưới. Nút trên ghế gửi lựa chọn ngay. Có thể chọn lại, bấm **Hủy chọn** hoặc không làm gì để bỏ lượt. Chỉ lựa chọn cuối cùng được server chấp nhận trước hạn có hiệu lực. **Ẩn vai** cũng giấu kỹ năng và hội thoại riêng.
4. Sau 30 giây ban đêm và 12 giây của Phù Thủy, cả phòng thấy danh sách người chết hoặc dòng **Đêm qua không có ai chết**. Vai hiển thị theo luật phòng. Nguyên nhân tử vong được giữ kín. Người chết chỉ đọc chat làng và có thể chat riêng với nhau nếu phòng cho phép. Quản trò có thể dừng ván thử rồi bắt đầu lại để chia vai mới.
5. Nhấn Ctrl+C để dừng. Muốn chạy riêng với người thật, dùng `make run` rồi mở [http://localhost:8080/](http://localhost:8080/). Cần 5–10 người chơi và một quản trò. Dùng ít nhất 7 người chơi để thử hai Sói.

| Vai | Thao tác và kết quả |
|---|---|
| Ma Sói | Bấm **Cắn** một người ngoài bầy. Hòa phiếu cao nhất hoặc không có phiếu thì không cắn. Kênh Sói chỉ dành cho Sói sống trong hai pha đêm. |
| Tiên Tri | Bấm **Soi** một người khác. Khi chuyển sang lượt Phù Thủy, mở **Kết quả soi** để xem vai chính xác. Giữ tối đa 32 kết quả gần nhất trong ván. |
| Bảo Vệ | Có thể tự bảo vệ. Không chọn cùng người hai đêm liên tiếp. Chỉ chặn đòn cắn. |
| Phù Thủy | Bấm **Cứu** nếu còn bình và có nạn nhân, kể cả bản thân. Hoặc bấm **Đầu độc** trên ghế người khác. Mỗi loại một bình trong ván, tối đa một bình mỗi đêm. Đổi lựa chọn không làm mất bình. |
| Dân Làng | Chờ bình minh, tham gia chat công khai khi thảo luận và bỏ phiếu nếu còn sống. |

[Client mẫu](tests/demo_game.py) dùng đúng giao thức của người chơi. Sói chọn ghế hợp lệ đầu tiên và báo đồng đội. Tiên Tri soi ghế khác đầu tiên, Bảo Vệ chọn ghế khác hợp lệ cuối cùng, Phù Thủy cứu khi có thể và không tự dùng độc. Vì vậy đêm đầu có thể không ai chết. Có thể dùng `MASOI_FAST=1 make demo-night PORT=9090` để chạy nhanh nếu chỉ muốn quan sát.

### Thử đồng hồ với 5 client mẫu không hành động

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make -j4
make demo-game PORT=9090
```

Chờ terminal in địa chỉ rồi mở [trang demo](http://localhost:9090/) trên Windows. [demo_game.py](tests/demo_game.py) mở 5 kết nối WebSocket, tự đăng ký và tham gia phòng đầu tiên. Mọi luật và thời hạn vẫn do server C xử lý. Demo dùng SQLite trong RAM, chỉ dùng mật khẩu thử. Nhấn Ctrl+C để dừng cả server và các client mẫu. Tài khoản demo sẽ mất khi dừng.

1. **Tab A** đăng ký, đăng nhập và bấm **Tạo phòng**. Chờ đủ 5/10 người. Quản trò đứng ngoài danh sách ghế.
2. **Tab B** đăng ký bằng một tên khác và **Tham gia** trước khi A bắt đầu. Khi đó phòng có 6 người chơi. Nếu chỉ cần xem đồng hồ từ phía quản trò thì bỏ qua bước này.
3. A bấm **Bắt đầu ván**. A chỉ thấy chế độ quan sát. B thấy vai riêng, có thể **Ẩn vai** và **Xem vai**. Mở F12 → Network → WS trước khi tải trang để xem các gói `game.state` trên kết nối `/ws`. Lúc bắt đầu, danh sách `players` không chứa vai. Chỉ Sói có `self.wolfIds`.
4. Quan sát hai đồng hồ và màu trời. Trong **Thảo luận**, B gửi tin được khi còn sống, A chỉ đọc. Ban đêm có kênh riêng của Sói. Sau 18 giây bắt đầu đêm thứ hai kể cả khi không ai gửi lệnh.
5. Tải lại B, đăng nhập lại đúng tài khoản. Server khôi phục ghế, vai và thời gian còn lại. Nếu quản trò tạm mất kết nối, ván vẫn tiếp tục.
6. A bấm **Hủy ván** và xác nhận để trở về phòng chờ mà không công bố vai hoặc kết quả. Hủy chỉ áp dụng khi chưa phân thắng thua. Trong ván, server ẩn phòng khỏi sảnh, khóa vào phòng, rời phòng, mời và loại theo quyền quản trò.

### Chạy với người chơi thật

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make run
```

Mở [http://localhost:8080/](http://localhost:8080/) và dùng 6–11 tài khoản khác nhau trên các tab, gồm một quản trò và 5–10 người chơi. Tài khoản lưu ở `data/users.db`. Phòng và ván chỉ tồn tại trong RAM. Muốn thử nhanh với người thật dùng `MASOI_FAST=1 make run`. Dừng bằng Ctrl+C trước khi đổi chế độ.

| Pha | Mặc định | Thử nhanh |
|---|---:|---:|
| Ban đêm | 30 s | 5 s |
| Lượt Phù Thủy | 12 s | 2 s |
| Bình minh | 4 s | 1 s |
| Thảo luận | 60 s | 6 s |
| Bỏ phiếu | 30 s | 3 s |
| Tổng kết ngày | 4 s | 1 s |
| **Cả vòng** | **140 s** | **18 s** |

Thời gian hiển thị bảng vai cuối ván được tính riêng. Nếu thắng ở bình minh, server bỏ qua thảo luận và bỏ phiếu ngày đó.

### Test tự động

```bash
make test-vote
make test-night
make test-game
make test
```

Chạy `make test-vote` để kiểm tra giai đoạn 5.4 và 10.1–10.2, gồm 6 nhóm [kiểm thử C](tests/test_vote.c) và 9 nhóm [kiểm thử WebSocket](tests/test_vote.py) với ba ván cùng hoạt động.

Các bài test tự mở server tạm. `make test-night` chạy 5 nhóm [kiểm thử luật đêm bằng C](tests/test_night.c) và 8 nhóm [kiểm thử qua WebSocket](tests/test_night.py) qua hai đêm. `make test-game` chạy 4 nhóm [kiểm thử C](tests/test_game.c) dùng thời điểm giả lập và 6 nhóm [kiểm thử WebSocket](tests/test_game.py) chạy hết một vòng nhanh thực tế. `make test` chạy lại 89 nhóm, bao gồm 3 nhóm LAN và 8 nhóm kiểm tra kết nối và lưu tài khoản Internet. Phép đo tải chạy riêng bằng `make test-load`.

[vote.c](server/game/vote.c) nhận, đổi, rút và kiểm phiếu. `game_winner()` trong [game.c](server/game/game.c) xét kết quả sau đêm và sau bỏ phiếu.

- [game.c](server/game/game.c) trộn vai, đặt hạn và chuyển pha. [view.c](server/game/view.c) tạo dữ liệu riêng theo người nhận.
- [night.c](server/game/night.c) kiểm tra lựa chọn, chốt mục tiêu và xử lý bình minh. [chat.c](server/room/chat.c) tách người nhận giữa kênh Sói và kênh công khai.
- [room.c](server/room/room.c) quản lý quyền, giữ ghế và chọn thời gian chờ cho [loop.c](server/net/loop.c).
- [game.js](web/js/game.js) hiển thị vai và đếm ngược. [game.css](web/css/game.css) tạo cảnh ngày đêm.

## Chạy giai đoạn 4 trên WSL 2

Mở Ubuntu từ PowerShell bằng `wsl -d Ubuntu-24.04` hoặc mở terminal WSL trong VS Code. Giai đoạn này dùng lại các thư viện của giai đoạn 3.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make
make run
```

Mở [http://localhost:8080/](http://localhost:8080/) trên Windows. Nếu cổng bận, dừng bản server cũ bằng Ctrl+C hoặc chạy `make run PORT=9090` và mở [http://localhost:9090/](http://localhost:9090/). Muốn thử mà không ghi tài khoản vào ổ đĩa, dùng `MASOI_DB=:memory: make run` thay cho `make run`. Chỉ dùng mật khẩu thử vì kết nối loopback hiện dùng HTTP và WS.

### Kiểm tra bằng 3 tab

| Bước | Thao tác | Kết quả mong đợi |
|---|---|---|
| 1 | Đăng nhập **3 tài khoản khác nhau** trên các tab A, B, C | Mỗi tab có tên và mã riêng. Dùng cùng tài khoản sẽ thu hồi phiên cũ. |
| 2 | A bấm **Tạo phòng** | A là quản trò. Sảnh B và C tự hiện mã 4 ký tự và 0/10 ghế. |
| 3 | A nhập tên tài khoản B, bấm **Mời bạn**. B bấm **Chấp nhận** | B vào ghế 01. C không nhận lời mời. B không thấy nút mời hay loại. |
| 4 | C nhập mã, bấm **Vào bằng mã** hoặc chọn **Tham gia** | A, B và C cùng thấy 2/10 ghế. Quản trò không chiếm ghế. |
| 5 | B gửi tin tiếng Việt có emoji. C rời phòng rồi tạo phòng khác | A và B tiếp tục chat. C không nhận thêm tin của phòng cũ. |
| 6 | A bấm **Loại** dưới avatar B, xác nhận | B được đưa về sảnh, ghế trống trở lại. B có thể tham gia lại nếu còn chỗ. |
| 7 | B vào lại. A chọn **Giải tán phòng**, xác nhận | Cả A và B về sảnh. Phòng của C vẫn tồn tại. |

Phòng chờ và lời mời chỉ tồn tại trong RAM. Lời mời không giữ ghế. Người chơi rời phòng, đăng xuất hoặc mất kết nối sẽ trả ghế. Nếu quản trò rời, mất kết nối hay bị thay phiên do đăng nhập lại, phòng chờ đóng. Tải lại trang cũng đóng WebSocket cũ. Chat chỉ hiển thị từ lúc vào phòng và giữ tối đa 100 dòng trên trình duyệt. Không lưu nội dung chat vào SQLite.

### Test tự động

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make test-room
make test
```

[test_room.py](tests/test_room.py) chạy 8 nhóm test bằng 13 kết nối WebSocket thật trên cổng tạm, SQLite trong RAM. Các nhóm kiểm tra xác thực, sảnh và lời mời, quyền quản trò, cách ly chat, loại người, giới hạn 10 ghế, rời phòng và thay thế phiên. Không cần chạy server thủ công trước khi test tự động.

### Đọc mã nguồn

- [room.c](server/room/room.c) quản lý phòng, ghế, quyền và thông báo theo phiên. [chat.c](server/room/chat.c) kiểm tra tin nhắn và chuyển đến đúng thành viên.
- [loop.c](server/net/loop.c) gỡ người chơi trước khi tái sử dụng socket và tính lại sự kiện đọc/ghi cho mọi kết nối trước `poll()`. [websocket.c](server/net/websocket.c) xếp các frame nối tiếp nhau, giữ phần còn lại khi gửi thiếu.
- [room.js](web/js/room.js) xử lý sảnh, lời mời, lưới ghế, chat và hộp xác nhận. [room.css](web/css/room.css) định dạng giao diện. Xem [giao thức JSON](docs/websocket.md) để đối chiếu với DevTools.

## Chạy giai đoạn 3 trên WSL 2

Mở PowerShell, chạy `wsl.exe -d Ubuntu-24.04` hoặc mở terminal Ubuntu trong VS Code. Các lệnh sau chạy từ thư mục dự án trong Ubuntu.

### Build và chạy

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make
make run
```

Máy đang phát triển có OpenSSL cùng Jansson, SQLite và libsodium giải nén từ gói Ubuntu ở `build/deps`. Makefile ưu tiên thư viện cục bộ nếu có. Trên máy mới, chạy `sudo apt update` rồi `sudo apt install build-essential libssl-dev libjansson-dev libsqlite3-dev libsodium-dev python3 curl netcat-openbsd` trước khi build. `make clean` giữ nguyên thư viện cục bộ và dữ liệu tài khoản.

Sau khi thấy `Listening on 127.0.0.1:8080`, giữ terminal này mở và vào [http://localhost:8080/](http://localhost:8080/) trên Windows. Server chỉ lắng nghe loopback. Nếu cổng bận, chạy `make run PORT=9090` và mở `http://localhost:9090/`. Trang tự chọn cổng WebSocket tương ứng. Nếu localhost không phản hồi, thử `http://127.0.0.1:8080/` và kiểm tra bằng curl trong WSL.

Nhấn Ctrl+C để dừng. Chạy lại `make run` sau khi chỉnh HTML, CSS, JS hoặc SVG vì server nạp tệp vào RAM lúc khởi động. Tải lại trang sau khi khởi động lại. Mở trực tiếp `index.html` qua file:// sẽ không kết nối được với server.

### Test tài khoản bằng hai tab

1. Mở [trang chính](http://localhost:8080/) và chờ **Đã kết nối**. Chọn **Đăng ký**. Tên gồm 3–24 chữ cái ASCII, số hoặc dấu gạch dưới. Mật khẩu dài 8–128 ký tự Unicode. Dùng mật khẩu thử riêng vì bản cục bộ truyền qua HTTP và WebSocket chưa có TLS.
2. Nhập hai mật khẩu khác nhau để kiểm tra cảnh báo. Nhập lại cho khớp và gửi. Khi đăng ký thành công, giao diện trở về đăng nhập và giữ tên vừa dùng.
3. Thử đăng ký lại với chữ hoa, chữ thường khác nhau. Ví dụ `Soi_03` và `soi_03` là cùng tên. Server chỉ tạo một tài khoản.
4. Thử đăng nhập sai, sau đó nhập đúng mật khẩu. Kiểm tra tên và mã người chơi. Nếu nhập sai, server trả chung một thông báo cho sai mật khẩu và tài khoản không tồn tại.
5. Đăng nhập cùng tài khoản ở tab B. Tab A sẽ mất phiên và báo tài khoản đã đăng nhập ở nơi khác. Chọn **Đăng xuất** ở B. Thử đăng nhập lại và tải lại trang. Mỗi phiên gắn với một kết nối nên tải lại trang yêu cầu đăng nhập lại.
6. Dừng server bằng Ctrl+C, chạy lại `make run` rồi mở lại trang. Đăng nhập bằng tài khoản cũ và đối chiếu mã người chơi.

### Dữ liệu, luồng xử lý và test tự động

Từ thư mục gốc, chạy `make test-auth` để kiểm tra 8 nhóm tài khoản hoặc `make test` để chạy tất cả. Các bài test tự tạo server, cổng và SQLite tạm. Xem [test_auth.py](tests/test_auth.py) để theo dõi kiểm tra tên trùng, xác thực, lưu dữ liệu qua lần khởi động lại, thay thế phiên, giới hạn tần suất và xử lý song song khi SQLite bị khóa.

Tệp mặc định của chế độ cục bộ và LAN là `data/users.db`. Thư mục này bị loại khỏi Git và không nằm trong danh sách tệp HTTP. Đặt `MASOI_DB` để dùng đường dẫn khác. Ví dụ `MASOI_DB=:memory: make run PORT=9090` dùng SQLite trong RAM, mất dữ liệu khi dừng. Chỉ dùng tài khoản thử. [Chế độ Internet](docs/internet.md) có tệp SQLite riêng khi chạy `make online`.

- [auth.js](web/js/auth.js) gửi lệnh qua `/ws`, chỉ gửi mật khẩu một lần cho mỗi yêu cầu và không lưu mật khẩu trong localStorage.
- [command.c](server/protocol/command.c) kiểm tra JSON, giới hạn tần suất và xác định phiên từ kết nối. Mỗi kết nối có tối đa một yêu cầu đăng ký hoặc đăng nhập đang chờ.
- [worker.c](server/auth/worker.c) giữ hàng đợi tối đa 16 yêu cầu và một luồng pthread. Luồng này xử lý truy vấn và băm rồi báo cho `poll()` qua `eventfd`. Không giữ khóa hàng đợi khi xử lý SQLite hoặc Argon2id.
- [account.c](server/auth/account.c) dùng [truy vấn có tham số](https://www.sqlite.org/c3ref/bind_blob.html) và [libsodium](https://doc.libsodium.org/password_hashing/default_phf). Bảng `users` chứa `id`, `username`, `password_hash` và `created_at`. Chuỗi băm chứa salt và tham số Argon2id.
- [loop.c](server/net/loop.c) đối chiếu ID kết nối và ID yêu cầu trước khi áp dụng kết quả. Đăng nhập mới thành công sẽ đóng phiên cũ bằng mã WebSocket 4001.

## Chạy giai đoạn 2 trên WSL 2

Dùng cùng lệnh `make run` với giai đoạn 3. Mở [trang thử WebSocket](http://localhost:8080/test.html) ở hai tab. Nếu đổi cổng, giữ đường dẫn `/test.html`.

### Kiểm tra bằng hai tab

1. Mở hai tab tại cùng URL. Cả hai phải hiện **Đã kết nối** và thông báo đã nhận `hello`.
2. Gửi `Xin chào Ma Sói 🐺` ở tab A. A phải có một dòng **Bạn** và một dòng **Server** giống nội dung, kèm thời gian khứ hồi tính bằng ms. B không nhận tin của A.
3. Nhấn **Ngắt kết nối** ở A. Kiểm tra mã 1000, ô nhập bị khóa và tab B vẫn gửi được. Nhấn **Kết nối lại** ở A và gửi thử lần nữa. **Xóa nhật ký** chỉ xóa nội dung hiển thị.
4. Nhấn F12 → Network → WS rồi tải lại trang. Chọn `ws`, xem HTTP 101 trong Headers và các thông điệp JSON trong Messages. Thử gửi thêm một tin để thấy hai chiều.

### Test bằng terminal Ubuntu thứ hai

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
curl -i http://127.0.0.1:8080/test.html
make test-ws
make test
```

Lệnh curl cần server đang chạy và trả về HTTP 200 cùng HTML. Hai lệnh test tự mở server ở cổng tạm, không cần chạy `make run` trước. `make test-ws` có 8 nhóm kiểm tra trong [test_ws.py](tests/test_ws.py). Bài kiểm tra timeout cố ý chờ khoảng 5 giây.

| Nhóm | Kết quả mong đợi |
|---|---|
| HTTP và lỗi HTTP | Phục vụ đúng HTML, CSS, JS, SVG. Từ chối tệp ngoài danh sách, sai phương thức, Host, Origin, khóa, phiên bản hoặc header quá dài. |
| TCP và frame | Bắt tay đúng khóa mẫu, phát hello, xử lý dữ liệu bị tách hoặc gộp, echo đủ 16 KiB và đóng đúng mã. |
| Phân mảnh và lỗi giao thức | Ghép văn bản UTF-8 bị cắt giữa ký tự, trả pong xen giữa, từ chối frame sai bằng 1002, 1003, 1007 hoặc 1009. |
| JSON và nhiều client | JSON sai trả lỗi và giữ kết nối. 16 client đồng thời chỉ nhận tin của chính mình. |
| Timeout | Đóng kết nối HTTP gửi thiếu header sau 5 giây, sai số tối đa khoảng một lượt poll. |

### Luồng xử lý trong mã C

1. [loop.c](server/net/loop.c) dùng `poll()` và socket non-blocking như giai đoạn 1. [connection.c](server/net/connection.c) lưu trạng thái, dữ liệu chưa xử lý và offset ghi riêng cho từng kết nối. Khi còn phản hồi, server ưu tiên ghi rồi xử lý tiếp dữ liệu đã đọc sẵn.
2. [http.c](server/net/http.c) chờ đủ header HTTP/1.1. Với GET thông thường, trả tệp trong danh sách và đóng sau khi gửi hết. Với `GET /ws`, kiểm tra yêu cầu nâng cấp rồi chuyển sang WebSocket.
3. [websocket.c](server/net/websocket.c) tính khóa bắt tay bằng OpenSSL EVP, giải mask, ghép frame và xử lý ping/pong/close. Server gửi ping sau 30 giây và chờ pong tối đa 10 giây. Trình duyệt tự trả pong.
4. [command.c](server/protocol/command.c) đọc JSON bằng Jansson. Lệnh `echo` hợp lệ được trả nguyên vẹn cho kết nối gửi. Xem [giao thức](docs/websocket.md) và [mã client](web/js/socket.js).

## Chạy giai đoạn 1 trên WSL 2

Trong PowerShell, chạy `wsl.exe -d Ubuntu-24.04`, hoặc mở terminal Ubuntu trong VS Code. Các lệnh bên dưới chạy trong Ubuntu. Nếu thiếu công cụ, chạy `sudo apt update` rồi `sudo apt install build-essential python3 netcat-openbsd`.

### 1. Build và chạy ở terminal A

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make
make run-echo
```

Chế độ TCP thuần tương ứng `./build/server --echo 8080`. Nếu đang chạy web ở 8080, dùng `make run-echo PORT=9090` và đổi cổng trong lệnh nc.

### 2. Test thủ công ở terminal B và C

Mở hai terminal Ubuntu khác, chạy cùng lệnh sau ở mỗi terminal.

```bash
nc 127.0.0.1 8080
```

1. Gõ `Xin chào từ B` rồi Enter bên B. B thấy dòng vừa gõ và một dòng server gửi lại. C không nhận dòng đó.
2. Gõ `Tin nhắn C` bên C. Chỉ C nhận bản echo.
3. Nhấn Ctrl+C ở B, gửi thêm một dòng ở C. C vẫn nhận đúng dữ liệu. Có thể mở lại B và kết nối tiếp.
4. Để kiểm tra một lần mà không cần gõ tương tác, chạy `printf 'Ma Sói\n' | nc -N 127.0.0.1 8080` trong terminal trống. Kết quả là đúng một dòng `Ma Sói`. Tùy chọn `-N` đóng chiều gửi của client khi hết đầu vào, vẫn cho phép đọc phản hồi.
5. Nhấn Ctrl+C ở terminal A để dừng server. Lệnh `ss -ltn 'sport = :8080'` sẽ không còn dòng LISTEN của server.

### 3. Test tự động

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
make test-net
```

`make test-net` tự build nếu cần, khởi chạy server riêng với cổng 0 để Linux chọn cổng trống, rồi dừng server đó. Python 3 chỉ dùng làm client kiểm thử với thư viện chuẩn. Kết quả gồm 7 dòng PASS của giai đoạn 1 và một dòng PASS kiểm tra ping chủ động cùng timeout pong bằng đồng hồ giả.

| Test | Điều được kiểm tra |
|---|---|
| `partial send, EAGAIN, byte order and EOF` | Bài test C ép bộ đệm gửi đầy, kiểm tra gửi tiếp đúng vị trí và đóng khi hết dữ liệu. |
| `test_many_clients` | 32 client cùng kết nối, nhận đúng nội dung tiếng Việt, không lẫn dữ liệu. |
| `test_stream_and_half_close` | Gửi 256 KiB nhị phân thành nhiều phần, đóng chiều ghi, nhận đủ dữ liệu theo thứ tự trước EOF. |
| `test_slow_reader` | Một bên tạm ngừng đọc đến khi gửi bị chặn. Bên khác vẫn nhận phản hồi. Khi đọc lại, bên chậm nhận đủ số byte đã gửi. |
| `test_reset_and_reuse` | 150 lần kết nối và ngắt đột ngột trong khi một kết nối khác vẫn hoạt động. |
| `test_capacity` | 128 kết nối đang dùng được giữ nguyên. Server đóng kết nối thứ 129. |
| `shutdown` | Server dừng với mã thành công khi nhận SIGTERM. |

Chạy `make clean` để xóa các tệp do Make tạo, rồi `make` để biên dịch lại.

### Đọc mã nguồn

- [main.c](server/main.c) xử lý cổng và tín hiệu SIGINT, SIGTERM. Cổng mặc định là 8080.
- [loop.c](server/net/loop.c) tạo listener, đặt `SOCK_NONBLOCK` trên listener và từng socket của `accept4()`, theo dõi bằng `poll()`. Mỗi lượt nhận tối đa 16 kết nối mới. Timeout 500 ms giúp kiểm tra cờ dừng ngay cả khi không có dữ liệu.
- [connection.c](server/net/connection.c) đọc tối đa 16 KiB mỗi lượt ở chế độ TCP echo. Khi chưa gửi hết, chỉ chờ `POLLOUT` và giữ vị trí gửi tiếp. Khi gửi xong, chuyển về `POLLIN`. 16 KiB là kích thước mỗi lần xử lý, không giới hạn độ dài luồng TCP.
- [test_connection.c](tests/test_connection.c) kiểm thử xử lý bộ đệm. [test_net.py](tests/test_net.py) kiểm thử qua kết nối TCP thật.

## Kiến trúc hệ thống

```mermaid
flowchart LR
    A["Trình duyệt Windows<br/>HTML · CSS · JS"] <-->|"HTTP / và WebSocket /ws<br/>TCP 8080"| B
    subgraph WSL["Ubuntu 24.04 · Một tiến trình C"]
        B["Socket non-blocking<br/>poll()"] <--> C["HTTP · WebSocket<br/>JSON"]
        C <--> D["Phiên và phân quyền"]
        D <--> E["Phòng · Chat · Luật chơi<br/>Đồng hồ từng phòng"]
        D <-->|"Hàng đợi"| F["Luồng xử lý tài khoản"]
        F <--> G[("SQLite")]
    end
```

### Lộ trình build, chạy và test

Đã triển khai đến hết giai đoạn 8.

| Giai đoạn | Build | Chạy | Test và tiêu chí hoàn thành |
|---|---|---|---|
| 1. TCP nhiều client | `make` | `make run-echo` | `make test-net` và mở hai terminal `nc 127.0.0.1 8080`. Mỗi bên nhận đúng dữ liệu của mình. Ngắt hoặc ngừng đọc một bên, bên kia vẫn hoạt động. |
| 2. HTTP và WebSocket | `make` với `libssl-dev`, `libjansson-dev` | `make run`, thay echo TCP bằng HTTP và `/ws` | `make test-ws`. Hai tab nhận HTTP 101 và `hello`. Kiểm tra frame bị chia, gộp, ping, close và dữ liệu sai. |
| 3. Tài khoản | `make` thêm `libsqlite3-dev`, `libsodium-dev`, `-pthread` | `make run`, đăng ký rồi đăng nhập | `make test-auth`. Tên trùng, sai mật khẩu, đăng nhập lại sau khi khởi động lại, client khác vẫn nhận phản hồi trong lúc băm. |
| 4. Phòng chờ và chat | `make` | `make run`, mở nhiều tab bằng các tài khoản khác nhau | `make test-room`. Thử mời, vào, loại, vượt 10 ghế, giả làm quản trò, chat ở hai phòng độc lập. |
| 5.1–5.2. Phân vai và đồng hồ | `make` | `make demo-game PORT=9090` hoặc `make run` | `make test-game`. Kiểm tra 5–10 ghế, vai riêng, thời hạn, đổi pha, kết nối lại và dừng ván. |
| 5.3. Hành động đêm | `make` | `make demo-night PORT=9090` | `make test-night`. Kiểm tra quyền, bảo vệ, thuốc, soi, chat riêng và bình minh. |
| 5.4. Bỏ phiếu và kết thúc ván | `make` | `make demo-vote PORT=9090` hoặc `make run` | `make test-vote`. Kiểm tra hòa phiếu, loại người, thắng thua, công bố vai và tự trở lại phòng chờ. |
| 6. Giao diện và tích hợp | `make` | `make run` hoặc `make demo-vote PORT=9090` | `make test-ui`, `make test-ws` và thử hai tab. Kiểm tra avatar, ngày đêm, chat, đồng hồ, vai riêng và kết quả. |
| 7. Tích hợp và phục hồi | `make -j4` | `make demo-reconnect PORT=9090` | `make test-integration`, `make test-net`, `make test-load` và `make -j4 test`. |
| 8. Chơi trên LAN | `make` | `make demo-lan LAN_IP=192.168.1.25 PORT=9090` với IP Windows thực | `make test-lan`, sau đó kiểm tra `/test.html` và thử vào phòng từ máy thứ hai theo [hướng dẫn LAN](docs/lan.md). |
| 9. Chơi qua Internet | `make` với OpenSSL | `make online` hoặc `make online-demo` | `make test-internet` trên loopback, tự kiểm tra HTTPS/WSS khi khởi động và [thử từ hai mạng](docs/internet.md). |
| 10.1–10.2. Phiếu công khai, ngưỡng và luật phòng | `make` | `make demo-vote PORT=9090` | `make test-vote`, thử hai tài khoản theo hướng dẫn đầu trang. |
| 10.3. Tương tác trong ván | `make` | `make demo-interactions PORT=9090` | `make -j4 test-interactions`, thử ghi chú, ngưỡng 75%, nhật ký, kênh người chết và mục tiêu Sói. |

Khi tới từng mốc, có thể cài các gói còn thiếu trong Ubuntu. `netcat-openbsd` cung cấp `nc` cho thử nghiệm TCP ban đầu.

```bash
sudo apt update
# Giai đoạn 1
sudo apt install build-essential git netcat-openbsd python3
# Giai đoạn 2
sudo apt install libssl-dev libjansson-dev
# Giai đoạn 3
sudo apt install libsqlite3-dev libsodium-dev
# Giai đoạn 9
sudo apt install openssl ca-certificates curl
```

Đường dẫn trên dùng cho bản chạy cục bộ. Windows thường truy cập được dịch vụ WSL qua [localhost](https://learn.microsoft.com/en-us/windows/wsl/networking). Trên máy khác, `localhost` trỏ về chính máy đó. Dùng [chế độ LAN](docs/lan.md) cho máy khác trên mạng riêng hoặc [HTTPS/WSS](docs/internet.md) để chơi qua Internet.
