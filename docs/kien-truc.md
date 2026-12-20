# Kiến trúc Ma Sói trực tuyến

[Lộ trình](../README.md) · [Giao thức WebSocket](websocket.md)

## 1. Phân chia trách nhiệm

Mỗi tab có một kết nối TCP đến C Server. Trình duyệt tự thực hiện WebSocket qua API JavaScript. C Server trực tiếp gọi `socket()`, `bind()`, `listen()`, `accept4()`, `recv()`, `send()`, `poll()` và `close()`. Không cần Node.js, Socket.IO hay tầng ứng dụng trung gian. Một tiến trình có thể chạy nhiều phòng độc lập.

### Chế độ Internet và TLS

Ở chế độ `--tunnel HOST`, trình duyệt nối HTTPS/WSS đến Cloudflare. Đường hầm mã hóa đi từ `cloudflared` trong WSL ra Cloudflare. Chặng HTTP/WS giữa `cloudflared` và server C chỉ đi qua `127.0.0.1`. Server kiểm tra tên miền, giao thức ngoài và Origin trước khi nâng cấp. Các lệnh, phiên, phòng và đồng hồ vẫn do tiến trình C điều khiển.

Ở chế độ `--tls HOST CERT KEY`, [tls.c](../server/net/tls.c) dùng OpenSSL để nhận HTTPS/WSS trực tiếp tại listener loopback. Mỗi socket có một `SSL` riêng. Bắt tay chia sẻ hạn 5 giây của HTTP. `SSL_ERROR_WANT_READ` và `SSL_ERROR_WANT_WRITE` xác định hướng chờ cho `poll()`. Khi OpenSSL còn dữ liệu đã giải mã, vòng lặp xử lý tiếp mà không ngủ chờ TCP. Nếu một lần ghi chưa xong, lần thử lại giữ nguyên số byte ban đầu dù phòng phát thêm sự kiện. Xem [các cách chạy và giới hạn](internet.md).

### Chế độ LAN trên Windows 11 và WSL 2

`make run` lắng nghe ở 127.0.0.1. Khi dùng `--lan LAN_IP BIND_IP`, [loop.c](../server/net/loop.c) thêm một socket lắng nghe tại IPv4 Linux được chọn trên cùng cổng. Cả hai dùng `accept4()` không chặn, chung bảng tối đa 128 kết nối, luồng tài khoản, dữ liệu phòng và đồng hồ. Mỗi listener nhận tối đa 16 kết nối mới trong một lượt. Vòng lặp chỉ báo sẵn sàng sau khi cả hai socket mở thành công.

```text
Trình duyệt máy chủ → localhost:cổng ──────────────→ listener 127.0.0.1 ┐
Trình duyệt máy khác → LAN_IP:cổng → Windows NAT → listener BIND_IP  ┴→ poll() → phòng và ván
```

Khi WSL 2 dùng NAT, Windows portproxy chuyển tiếp TCP, giữ nguyên Host và Origin mà client sử dụng. Mỗi kết nối LAN ghi nhớ địa chỉ Windows được phép. [http.c](../server/net/http.c) kiểm tra Host trước khi trả tệp và yêu cầu Origin cùng địa chỉ khi nâng cấp WebSocket. Với mirrored, IP LAN và IP Linux có thể trùng nhau. Xem [hướng dẫn LAN](lan.md).

### Dữ liệu theo thành phần

| Thành phần | Dữ liệu sở hữu | Quyết định |
|---|---|---|
| Web | Trạng thái đã lọc của người đang xem, avatar đang chọn, nội dung đang nhập | Hiển thị, gửi yêu cầu, ước lượng thời gian còn lại |
| Kết nối | Socket, bộ đệm đọc/ghi, trạng thái HTTP/WS, phiên đăng nhập | Nhận đủ thông điệp, gửi đúng kết nối, đóng an toàn |
| Tài khoản | SQLite với `users(id, username UNIQUE, password_hash)` | Đăng ký, kiểm tra mật khẩu |
| Phòng | Mã phòng, ID quản trò, tối đa 10 ghế, trạng thái kết nối | Kiểm tra thành viên, quyền mời, loại, bắt đầu, phạm vi chat |
| Ván | Vai, người còn sống, pha, hạn chót, hành động, phiếu, thuốc và kết quả | Phân vai, xét lệnh, giải quyết từng pha, xác định thắng thua |

**Bất biến quan trọng** — quản trò nằm ngoài mảng người chơi. Một phòng đủ 10 ghế có 11 người kết nối. Không dùng số mô tả tệp `fd` làm ID người chơi vì hệ điều hành có thể cấp lại nó sau khi đóng kết nối.

### Cấu trúc thư mục

```text
Makefile
server/
  main.c                 // Khởi tạo, cấu hình và dừng server
  net/
    loop.c               // poll, accept, read, write, timeout
    connection.c         // Bộ đệm và vòng đời socket
    http.c               // Tệp tĩnh và kiểm tra Upgrade
    websocket.c          // Handshake, frame, ping/pong, close
  protocol/
    command.c            // JSON thành lệnh có kiểu và kiểm tra dữ liệu
  auth/
    account.c            // SQLite và băm mật khẩu
    worker.c             // Hàng đợi công việc tài khoản
  room/
    room.c               // Quản trò, ghế, lời mời và kết nối lại
    chat.c               // Quyền gửi và tập người nhận
  game/
    game.c               // Chia vai, đồng hồ và chuyển pha
    view.c               // Chỉ xuất trường được phép cho từng người nhận
    night.c              // Hành động của bốn vai có kỹ năng ban đêm
    vote.c               // Phiếu ban ngày
web/
  index.html
  css/
  js/                    // Xác thực, phòng, ván, cảnh làng và avatar
  assets/                // Linh vật moon-pack.svg và nền forest.svg của trang test
tests/                   // Kiểm thử C và kiểm thử qua socket
docs/
```

Mỗi module C có header cho API công khai khi cần. Dùng C11, GCC, Make, `-Wall -Wextra -Wpedantic`. Viết chú thích ngắn bằng `//`, dành `/* ... */` cho giải thích dài. Giữ các hàm cùng nhiệm vụ gần nhau, tránh dòng trắng thừa.

## 2. Vòng lặp mạng

Một luồng chịu trách nhiệm toàn bộ socket, phiên, phòng và ván. Mọi thay đổi game được xử lý tuần tự. Mỗi phòng có hạn chót độc lập tính bằng `CLOCK_MONOTONIC`. Không chờ một client trả lời hoặc gọi `sleep()` để đếm ngược.

```text
Khởi tạo socket lắng nghe non-blocking và danh sách pollfd
Lặp khi server đang chạy
    Xử lý các hạn đã tới, tính số ms đến hạn gần nhất
    Gọi poll() cho listener, các client và kênh báo kết quả tài khoản
    Nếu EINTR, tính lại thời gian chờ và lặp lại
    Nếu listener sẵn sàng, accept4(..., SOCK_NONBLOCK | SOCK_CLOEXEC)
    Với từng client sẵn sàng, giới hạn số byte và lệnh trong lượt
        POLLIN  → recv vào bộ đệm → tách HTTP hoặc frame WS
        Khi đủ thông điệp → kiểm tra hạn → kiểm tra lệnh → cập nhật → xếp phản hồi
        POLLOUT → gửi tiếp từ vị trí đang dở
        EOF hoặc lỗi → xử lý ngắt kết nối và thu hồi tài nguyên
    Nhận kết quả tài khoản, xử lý các hạn vừa tới
```

- Đặt non-blocking cho cả listener và từng socket được chấp nhận. Lặp đọc, ghi hoặc accept đến `EAGAIN/EWOULDBLOCK` hoặc hết ngân sách lượt. Nếu còn thông điệp hoàn chỉnh trong bộ đệm ứng dụng, lên lịch xử lý ngay với timeout 0.
- `recv()` có thể chỉ trả vài byte hoặc chứa nhiều frame. Giữ phần thiếu. `recv() == 0` là EOF. Nếu có cả `POLLHUP` và `POLLIN`, đọc nốt dữ liệu trước khi thu hồi. Xử lý cả `POLLERR` và `POLLNVAL`.
- `send(..., MSG_NOSIGNAL)` có thể gửi thiếu. Giữ offset, chỉ đăng ký `POLLOUT` khi còn dữ liệu. Giới hạn hàng gửi 32 KiB mỗi client. Ngắt riêng client quá chậm nếu vượt mức.
- Đặt hạn cho bắt tay, ping/pong và đóng kết nối. Khi server không nhận lệnh, timeout của [poll(2)](https://man7.org/linux/man-pages/man2/poll.2.html) vẫn đánh thức vòng lặp để chuyển pha. Lệnh chỉ hợp lệ khi server xử lý trước hạn.
- Nạp sẵn các tệp web nhỏ trong danh sách cho phép khi khởi động. Không lấy đường dẫn tùy ý từ URL để mở tệp trên đĩa.

### Tài khoản và phiên

Từ giai đoạn 3, thêm một luồng C chuyên xử lý SQLite và [libsodium](https://doc.libsodium.org/password_hashing/default_phf) với `crypto_pwhash_str()` và `crypto_pwhash_str_verify()`. Dùng truy vấn tham số hóa. Giới hạn hàng đợi và tốc độ thử đăng nhập. Không ghi mật khẩu hoặc nội dung lệnh xác thực vào log.

Luồng mạng gửi công việc gắn với ID kết nối duy nhất và ID yêu cầu. Luồng tài khoản trả kết quả qua hàng đợi và đánh thức `poll()` bằng `eventfd`. Chỉ luồng mạng gắn phiên nếu kết nối và yêu cầu còn khớp. Cách này tránh làm chậm ván khi băm mật khẩu và tránh gắn nhầm phiên khi `fd` được dùng lại.

Tài khoản tồn tại sau khi khởi động lại. Phiên, phòng, chat và ván chỉ ở RAM trong bản đầu. Mỗi tài khoản có một phiên hoạt động và thuộc tối đa một phòng. Đăng nhập lại thành công thay thế kết nối cũ. Chỉ kết nối hiện hành được thay đổi trạng thái ghế.

## 3. Quyền trong phòng

Các quy tắc chi tiết dưới đây là **đề xuất cho bản đầu**. Có thể điều chỉnh thời lượng, tỉ lệ vai và cách xử lý hòa khi thử với nhóm thật.

| Thao tác | Quản trò | Người đang chơi |
|---|---|---|
| Tạo phòng | Người tạo tự động làm quản trò | Vào bằng mã hoặc chấp nhận lời mời |
| Mời, loại, bắt đầu | Chỉ trong phòng chờ của mình | Không có quyền |
| Xem vai khi đang chơi | Chỉ thấy thông tin công khai | Vai của mình và thông tin do kỹ năng cho phép |
| Hành động, bỏ phiếu | Không tham gia | Còn sống, đúng pha và đúng quyền |
| Chat | Chat ở phòng chờ, chỉ đọc kênh công khai khi chơi | Phòng chờ, thảo luận và bỏ phiếu khi sống, kênh Sói ban đêm nếu là Sói còn sống, kênh người chết nếu đã bị loại và phòng cho phép |

Lời mời gửi tới tài khoản đang online và không giữ ghế. Khi vào, server kiểm tra lại trạng thái phòng và sức chứa. Chỉ bắt đầu khi có 5–10 người chơi đang kết nối. Trong ván, khóa danh sách ghế. Người chết theo dõi thông tin công khai, giữ thông tin riêng đã biết và có thể trò chuyện ở kênh người chết nếu phòng cho phép.

Ở phòng chờ, người chơi thoát sẽ trả ghế. Quản trò rời phòng chờ thì giải tán phòng. Trong ván, mất mạng giữ nguyên ghế, vai và hành động đã ghi nhận. Thiếu hành động khi hết giờ được tính là bỏ lượt. Đăng nhập lại trả về trạng thái đã lọc. Nếu quản trò mất mạng, ván vẫn tiếp tục tự động. Sau kết quả, quay về phòng chờ nếu quản trò còn kết nối, nếu không thì đóng phòng. Phòng không còn kết nối nào được dọn sau thời gian chờ cấu hình.

## 4. Vòng đời ván

Trong `NIGHT`, server cập nhật `self.wolfPicks` riêng cho từng Sói sống khi có Sói chọn, đổi hoặc hủy mục tiêu. Kết quả Bảo Vệ và Soi không nằm trong bảng này. Người đã chết có thể gửi `chat.dead` khi phòng cho phép. [chat.c](../server/room/chat.c) kiểm tra trạng thái sống của từng người nhận. Tin riêng không được phát công khai cuối ván.

[interactions.js](../web/js/interactions.js) dựng nhật ký từ vòng hiện tại, vòng tử vong công khai và tối đa 32 lượt bỏ phiếu đã chốt. Khi đồng bộ lại, client dựng lại nhật ký từ trạng thái server. Ghi chú suy luận chỉ tồn tại trong bộ nhớ trình duyệt cho tài khoản và ván hiện tại.

Mỗi `Room` giữ một `GameSettings` riêng. Quản trò gửi `room.settings` ở phòng chờ. Server kiểm tra toàn bộ giá trị trước khi cập nhật và phát `room.state` cho các thành viên. Khi bắt đầu, server sao chép cấu hình vào `Game` để tính hạn từng pha và quyết định có công khai vai khi chết hay không. Kết thúc hoặc dừng ván chỉ xóa trạng thái ván. Phòng mới luôn lấy cấu hình mặc định.

**Vòng lặp ván chơi.** [room.c](../server/room/room.c) lưu một `Game` cho mỗi phòng. `game_start()` chia vai ngay khi bắt đầu rồi vào đêm đầu tiên. `room_tick()` chọn thời gian chờ nhỏ nhất giữa 500 ms, hạn chuyển pha và hạn dọn phòng trống. [game.c](../server/game/game.c) tính hạn tiếp theo từ hạn trước để tránh cộng dồn độ trễ. Mỗi lần đổi pha, [view.c](../server/game/view.c) tạo một bản trạng thái riêng cho từng kết nối.

Vòng hiện tại là `NIGHT → WITCH → DAWN → DISCUSS → VOTE → RESOLVE → NIGHT`. Bình minh và tổng kết ngày dài 4 giây mỗi pha. Với thời lượng mặc định, toàn vòng dài 140 giây hoặc 18 giây nếu chạy `MASOI_FAST=1`. Quản trò có thể hủy trước khi ván có kết quả. Trong ván, nếu quản trò mất mạng nhưng người chơi vẫn còn kết nối, các pha vẫn tiếp tục. Phòng trống hoàn toàn được giữ tối đa 120 giây.

Trong [night.c](../server/game/night.c), `night_choose()` lưu lựa chọn riêng theo ghế đã xác thực. Lựa chọn vẫn hiệu lực khi mất kết nối. `night_lock()` chốt Sói, Bảo Vệ và Tiên Tri khi rời `NIGHT`. `night_resolve()` chốt bình của Phù Thủy rồi cập nhật `death_round` cho từng nạn nhân khi rời `WITCH`. Nếu `poll()` trở về trễ nhiều pha, server xử lý các lựa chọn đang chờ trước khi bỏ qua những vòng trống. [chat.c](../server/room/chat.c) gửi tin Sói trực tiếp tới từng Sói sống cùng phòng trong cả hai pha đêm.

[vote.c](../server/game/vote.c) giữ một `vote_id` trong từng ghế. Khi rời `VOTE`, `vote_resolve()` tổng hợp số phiếu theo ghế rồi xóa lựa chọn cá nhân. Người bị loại giữ nguyên ghế, được ghi nhận `death_round` và `eliminated_id` để phân biệt với người chết ban đêm. `game.votes` cập nhật công khai từng lần chọn, đổi, rút. `voteHistory` lưu lựa chọn cuối của từng ghế trong 32 ngày gần nhất của ván.

`game_winner()` xét người còn sống sau `night_resolve()` và `vote_resolve()`. Khi có kết quả, server hiển thị hết `DAWN` hoặc `RESOLVE` rồi chuyển sang `FINISHED`. `game.result` công bố toàn bộ vai. Trước lúc đó `players[].role` chỉ xuất hiện với người đã chết nếu phòng bật công khai vai khi chết. Khi máy xử lý trễ, thời gian hiển thị kết quả vẫn đủ 15 giây hoặc 6 giây khi thử nhanh. Đến hạn, server xóa `Game` và gửi `room.state` tới các thành viên trực tuyến nếu còn quản trò. Nếu quản trò chưa quay lại, server gửi `room.closed` rồi giải phóng phòng.

`DEAL` diễn ra ngay trong `game_start()`.

```mermaid
stateDiagram-v2
    [*] --> LOBBY
    LOBBY --> DEAL: Quản trò bắt đầu
    DEAL --> NIGHT: Chia vai bí mật
    NIGHT --> WITCH: Chốt mục tiêu của Sói và Bảo Vệ
    WITCH --> DAWN: Chốt thuốc và xử lý đêm
    DAWN --> FINISHED: Đủ điều kiện kết thúc
    DAWN --> DISCUSS: Ván tiếp tục
    DISCUSS --> VOTE: Hết giờ hoặc đủ 75% người sống đồng ý
    VOTE --> RESOLVE: Đếm phiếu và xử lý loại
    RESOLVE --> FINISHED: Đủ điều kiện kết thúc
    RESOLVE --> NIGHT: Sang đêm tiếp theo
    FINISHED --> LOBBY: Kết thúc hiển thị kết quả
```

### Phân vai bí mật

| Số người chơi | Ma Sói | Dân Làng | Tiên Tri | Phù Thủy | Bảo Vệ |
|---|---:|---:|---:|---:|---:|
| 5 | 1 | 1 | 1 | 1 | 1 |
| 6 | 1 | 2 | 1 | 1 | 1 |
| 7 | 2 | 2 | 1 | 1 | 1 |
| 8 | 2 | 3 | 1 | 1 | 1 |
| 9 | 2 | 4 | 1 | 1 | 1 |
| 10 | 2 | 5 | 1 | 1 | 1 |

Server trộn danh sách vai bằng Fisher–Yates với `randombytes_uniform()`. Mỗi người chỉ nhận vai của mình. Sói biết đồng đội. Không gửi danh sách vai bí mật rồi dùng CSS để che. Ván 5–6 người có thể thiên về phe Làng vì đủ ba vai đặc biệt, cần thử cân bằng.

### Diễn biến và cách giải quyết xung đột

1. **Đêm, 30 giây.** Mỗi Sói chọn một người sống ngoài phe Sói. Khi chốt pha, `night_lock()` lấy các mục tiêu có cùng số phiếu cao nhất và có ít nhất một phiếu. Nếu hòa, máy chủ dùng `randombytes_uniform()` của libsodium để chọn đúng một mục tiêu với xác suất bằng nhau. Không có phiếu thì không cắn. Bảo Vệ có thể tự bảo vệ nhưng không được lặp cùng mục tiêu hai đêm liên tiếp. Nếu Bảo Vệ chặn được cú cắn, máy chủ không chọn lại. Tiên Tri soi một người khác còn sống và nhận riêng vai chính xác khi chốt pha. Dân Làng chờ.
2. **Phù Thủy, 12 giây.** Nếu Bảo Vệ chặn thành công thì không còn nạn nhân cần cứu. Chỉ Phù Thủy còn sống và còn bình cứu mới nhận ID nạn nhân có thể cứu. Mỗi ván có một bình cứu và một bình độc, tối đa một bình mỗi đêm. Có thể tự cứu. Độc nhắm một người khác còn sống và không bị Bảo Vệ chặn. Giữ thời lượng pha cố định kể cả khi Phù Thủy chết để không lộ thông tin.
3. **Bình minh.** Áp dụng đồng thời các trường hợp tử vong sau cứu và độc, loại ID trùng. Công bố người chết và vai theo luật phòng, không tiết lộ nguyên nhân. Xét thắng thua sau toàn bộ kết quả đêm.
4. **Thảo luận, mặc định 60 giây.** Người còn sống chat công khai. Chat Sói đóng. Nếu phòng bật bỏ qua thảo luận, mỗi ghế sống được đồng ý hoặc rút ý kiến. Server giữ ý kiến khi mất mạng, tính ngưỡng bằng phép chia nguyên `(3 * alive + 3) / 4` và mở ngay pha bỏ phiếu đủ thời lượng khi đạt ngưỡng. Mọi phiếu treo cổ ban đầu đều trống.
5. **Bỏ phiếu.** Chọn một người khác còn sống. Mỗi người có một phiếu công khai, được chat, đổi hoặc rút đến hạn. Chỉ loại người dẫn đầu duy nhất khi đủ `max(2, floor(số người sống / 2))` phiếu. Mất kết nối không làm giảm ngưỡng. Xét thắng thua lần nữa.

Mỗi pha chỉ lưu lựa chọn hợp lệ cuối cùng của từng người. Khi giải quyết đêm, hành động đã chốt vẫn có hiệu lực nếu người thực hiện chết cùng đêm đó. Chỉ trừ thuốc khi chốt hành động hợp lệ.

**Thứ tự xét kết quả** — nếu không còn ai sống thì hòa. Nếu không còn Sói thì Làng thắng. Nếu số Sói sống lớn hơn hoặc bằng tổng số người sống thuộc phe Làng thì Sói thắng. Trường hợp còn lại tiếp tục ván. Không đếm quản trò, không loại người chỉ vì mất kết nối.

### Khôi phục giữa ván

Mỗi `Room` có một vé cho mỗi ghế và một vé cho quản trò. Khi `room_offline()` xử lý ngắt mạng, server tách `Connection` khỏi ghế và đặt hạn vé theo đồng hồ đơn điệu. Nếu thành viên cuối cùng rời ván, server cũng đặt hạn dọn phòng. Bộ đếm pha vẫn chạy. Mất mạng ở phòng chờ trả ghế ngay và quản trò mất mạng ở đó sẽ đóng phòng.

`room_restore()` đối chiếu mã ván, vé và hạn, sau đó lấy thông tin tài khoản từ `Game`. Cả đăng nhập bằng mật khẩu và nối bằng vé đều đi qua `room_resume()` để khôi phục ghế và thu hồi vé cũ. Luồng mạng là nơi duy nhất thay đổi liên kết giữa socket và ghế. Không ghi vé vào SQLite hoặc phát chung trong trạng thái phòng.

`web/js/auth.js` thử mở lại WebSocket theo lịch 1, 2, 4, 8, 8, 8, 8, 8 giây. Người chơi có thể bấm **Kết nối lại**. Khi ván còn hoạt động, trình duyệt có vé hợp lệ tự trở lại ván. Khi tab tải lại, cần đăng nhập. Mã đóng 4001 ngăn tab cũ tự giành lại phiên đăng nhập ở tab mới.

## 5. Màn hình web

Luồng chính đi từ đăng ký hoặc đăng nhập đến sảnh, phòng chờ, bàn chơi và kết quả. Giữ số ghế và vị trí avatar ổn định suốt ván để người chơi dễ theo dõi thảo luận.

[scene.js](../web/js/scene.js) dựng các lớp SVG cho bầu trời, núi, rừng và làng. [game.js](../web/js/game.js) đặt `data-sky` theo pha của server. CSS chuyển màu khi qua đêm, bình minh và ngày, đồng thời tắt chuyển động nếu người dùng bật `prefers-reduced-motion`.

[portraits.js](../web/js/portraits.js) dựng 10 avatar và 5 biểu tượng vai. [room.js](../web/js/room.js) gửi `profile.avatar` ở sảnh. Luồng tài khoản của server ghi mã avatar vào bảng `avatars` liên kết với `users.id`. Server giữ mã này trên kết nối và chép vào trạng thái ván khi chia vai để người mất kết nối vẫn có hình đại diện đúng trên bàn. Xem [giao thức avatar](websocket.md#giai-đoạn-6--avatar).

```text
┌ Phòng M7K2      Đêm 2 · 00:18       Còn sống 8/10 ┐
│                                                  │
│  [01]   [02]   [03]   [04]   [05]   │ Trò chuyện │
│  An     Bình   Chi    Duy    Hà     │ Thông báo  │
│  [06]   [07]   [08]   [09]   [10]   │ của ván    │
│  Lan    Nam    Sơn    Tú     Vy     │            │
│                                     │            │
│  Tiên Tri · Đã chọn 07 Nam  [Soi]   │ Kênh đóng  │
└──────────────────────────────────────────────────┘
```

- Phòng chờ dùng cùng lưới ghế, thêm mã phòng, ghế trống, danh sách mời và nút quản trò. Quản trò hiển thị riêng ở tiêu đề.
- Bàn chơi dùng avatar 2D tự vẽ, biểu tượng vai riêng, nền làng buổi sáng và rừng đêm. Dùng cả biểu tượng và chữ cho trạng thái đã chết, mất mạng, đang chọn. Chỉ bật nút phù hợp với hành động server cho phép.
- Khi màn hình hẹp, giảm số cột, đưa chat xuống dưới. Đồng hồ dùng thời gian còn lại do server gửi và `performance.now()` để nội suy. Khi về 0, khóa nút và đợi server gửi pha mới.
- Hướng mỹ thuật nguyên bản, lấy cảm hứng từ cách chơi suy luận xã hội với lưới người chơi và chat trực tiếp. Không sử dụng ảnh, biểu tượng, âm thanh hoặc bố cục sao chép từ Wolvesville.
