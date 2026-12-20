# Giao thức WebSocket v1

[Lộ trình](../README.md) · [Kiến trúc và luật](kien-truc.md)

## Giai đoạn 10.3 · Tương tác trong ván

`room.settings` bổ sung hai cờ Boolean `deadChat` và `allowSkip`, mặc định bật. Client cũ bỏ qua một trong hai cờ thì server giữ giá trị hiện có. Cả hai được khóa và đồng bộ cùng các luật khác.

```json
{"v":1,"id":"s1","type":"game.skip","data":{"gameId":"g0123456789abcdef","phaseId":4,"agree":true}}
```

Trong `DISCUSS` khi `allowSkip` bật, `game.state.data.skip` chứa `required` và `seats`. Chỉ người sống gửi được `game.skip`. Gửi `false` để rút, gửi lại cùng giá trị chỉ nhận `ok`. Khi số người đồng ý thay đổi dưới ngưỡng, server phát `game.skips` cho cả phòng. Ví dụ phần `data` với bảy người sống.

```json
{"gameId":"g0123456789abcdef","phaseId":4,"skip":{"required":6,"seats":[1,3,4]}}
```

Khi đủ 75% làm tròn lên, server phát ngay `game.state` với `phase = VOTE`, `phaseId` mới và thời lượng bỏ phiếu đầy đủ. `ballot.skipped` và lượt tương ứng trong `voteHistory` có giá trị `true` khi bỏ qua thành công. Các lựa chọn thảo luận bị xóa khi sang đêm mới.

```json
{"v":1,"id":"m1","type":"chat.dead","data":{"gameId":"g0123456789abcdef","phaseId":4,"text":"Chào mọi người!"}}
```

`chat.dead` chỉ dùng từ khi người gửi bị loại đến trước `FINISHED` và khi `deadChat` bật. Server gửi `chat.message` với `channel = DEAD` cho người chết cùng ván, kể cả người gửi. Luôn từ chối `chat.send` từ người chết. Chặn trường tự khai kênh hoặc người gửi. Tin nhắn không được phát lại khi nối lại hay công bố cuối ván. Sai quyền chat trả `CHAT_CLOSED`, sai quyền biểu quyết trả `FORBIDDEN`. Sai mã ván hoặc pha của lệnh hợp lệ trả `STALE_PHASE`.

Trong `NIGHT`, chỉ Sói sống nhận `self.wolfPicks`, một mảng các cặp `id` và `targetId` của Sói sống. Giá trị 0 chỉ chưa chọn hoặc đã hủy. Sau mỗi lựa chọn, server chỉ gửi lại trạng thái cá nhân cho Sói sống, không tiết lộ kết quả bảo vệ.

`players[].deathRound` chỉ có ở ghế đã chết. Web ghép trường này với `voteHistory` và vòng hiện tại để dựng nhật ký công khai sau khi đồng bộ. Ghi chú trên avatar chỉ tồn tại trong bộ nhớ tab, không có lệnh gửi ghi chú.

## Giai đoạn 10.1–10.2 · Cấu hình và phiếu công khai

Quản trò gửi đủ năm trường khi ở phòng chờ. Các thời lượng là số nguyên tính theo giây.

```json
{"v":1,"id":"rules1","type":"room.settings","data":{"night":30,"witch":12,"discuss":60,"vote":30,"revealOnDeath":true}}
```

Server trả `ok` rồi phát `room.state`. Cả `room.state`, `game.state` và `game.result` đều có `data.settings` gồm năm giá trị trên và cờ `fast` chỉ đọc do server đặt. Xem bảng thời lượng trong [hướng dẫn chạy](../README.md). Thiếu trường, sai kiểu, thừa trường hoặc gửi kèm `fast` trả `INVALID_COMMAND`. Thời lượng ngoài danh sách trả `INVALID_SETTINGS`. Người chơi thường không có quyền sửa (`FORBIDDEN`). Phòng đang chơi khóa cài đặt (`GAME_IN_PROGRESS`).

Trong pha `VOTE`, `game.state.data.ballot` chứa ảnh chụp phiếu hiện tại. Mỗi lần server nhận phiếu hợp lệ, tất cả thành viên nhận `game.votes`. Ví dụ phần `data` khi sáu người còn sống và ghế 01 nhận ba phiếu.

```json
{"gameId":"g0123456789abcdef","phaseId":5,"ballot":{"round":1,"required":3,"targets":[2,1,2,1,0,1,-1,-1,-1,-1]}}
```

Phần tử `targets[i]` là lựa chọn của ghế `i+1`. Giá trị -1 chỉ ghế trống hoặc đã chết, 0 chỉ người chưa chọn hoặc đã rút, số dương chỉ **số ghế** bị chọn. Khi gửi `game.vote`, `targetId` vẫn là **ID tài khoản** hoặc 0. Client đối chiếu `gameId` và `phaseId` trước khi cập nhật.

Server tính `required = max(2, floor(số người sống / 2))` trước khi loại người. Chỉ loại người dẫn đầu duy nhất đạt ngưỡng khi hết giờ. Sau lượt đầu, `voteHistory` lưu tối đa 32 lượt gần nhất theo thứ tự thời gian. Mỗi lượt có dạng như `ballot` kèm `status` và chỉ có `eliminatedSeat` nếu đã loại người. Khi `revealOnDeath` bật, `players[].role` xuất hiện cho người chết từ bình minh hoặc tổng kết ngày. Khi tắt, trường công khai này chỉ xuất hiện ở `FINISHED`.

## Giai đoạn 9 · HTTPS và WSS

Trang `https://game.example.org/` dùng `wss://game.example.org/ws`. Khi chạy `--tunnel game.example.org`, HTTP/1.1 từ proxy loopback phải có `Host: game.example.org` và `X-Forwarded-Proto: https`. Không dùng `X-Forwarded-Host` để chọn tên miền. Nâng cấp WebSocket yêu cầu thêm `Origin: https://game.example.org`. Qua `--tls localhost CERT KEY 8443`, chính OpenSSL nhận TLS và server yêu cầu `Host: localhost:8443` cùng `Origin: https://localhost:8443` khi nâng cấp.

Sai địa chỉ hoặc giao thức trả 403, lặp header định danh trả 400. Cả hai chế độ ẩn `/test.html`, `/js/socket.js` và từ chối lệnh `echo`. Sau HTTP 101, giao thức JSON v1, ping/pong và vé nối lại giữ nguyên. Xem [hướng dẫn Internet](internet.md).

## Giai đoạn 8 · Kết nối qua LAN

Máy chủ cục bộ dùng `Host: localhost:9090` hoặc `Host: 127.0.0.1:9090` khi chạy trên cổng 9090. Trong chế độ LAN, socket lắng nghe thứ hai chỉ chấp nhận Host khớp với IP được khai báo bằng `LAN_IP` và cổng server. Trên cổng HTTP mặc định 80, có thể bỏ số cổng. Windows portproxy giữ nguyên nội dung HTTP khi chuyển tiếp TCP.

Ví dụ với `LAN_IP=192.168.1.25 PORT=9090`, người chơi mở `http://192.168.1.25:9090/`. Web tự kết nối `ws://192.168.1.25:9090/ws` dựa vào `location.host`. Server kiểm tra `Host: 192.168.1.25:9090` và bắt buộc `Origin: http://192.168.1.25:9090` khi nâng cấp WebSocket trên listener LAN. Thiếu Origin, sai Host hay sai cổng trả HTTP 403. Kiểm tra này không thay thế xác thực hoặc firewall. Mọi lệnh JSON và quyền trong phòng giữ nguyên. Xem [cấu hình LAN](lan.md).

## Giai đoạn 7 · Khôi phục ván

Sau `game.state` đầu tiên, trình duyệt xin vé theo `gameId`. Chỉ tài khoản đã đăng nhập, đang ở đúng ván mới xin được vé. Server trả riêng `ok` chứa `data.ticket` là 64 ký tự hex, sinh từ 32 byte ngẫu nhiên. Xin vé lần nữa thay thế vé cũ. Không chia sẻ giá trị này khi chụp màn hình DevTools.

```json
{"v":1,"id":"t1","type":"auth.ticket","data":{"gameId":"g0000000000000001"}}
```

WebSocket mới đợi `hello` rồi gửi `auth.resume`. Hai trường dưới đây chỉ minh họa, cần thay bằng dữ liệu của cùng ván và cùng phiên.

```json
{"v":1,"id":"t2","type":"auth.resume","data":{"gameId":"g0000000000000001","ticket":"<vé của tab>"}}
```

Server xác định tài khoản từ vé trong phòng. Phản hồi thành công gồm `userId`, `username`, `inGame: true` và `avatar` nếu đã chọn. Server vô hiệu hóa vé cũ, thông báo tình trạng kết nối và gửi `game.state` hoặc `game.result` riêng cho từng người. Tab xin vé mới nếu còn chơi. Không phát lại lệnh cũ.

| Mã | Xử lý |
|---|---|
| `SESSION_ACTIVE` | Socket trước vẫn gắn với ghế. Chờ server nhận diện ngắt kết nối rồi thử lại. |
| `RESUME_EXPIRED` | Vé sai, đã dùng, bị thu hồi, hết hạn hoặc ván không còn. Đăng nhập lại bằng mật khẩu. |
| `INVALID_COMMAND` | Sai kiểu, độ dài hoặc gửi thừa trường như `userId`. |
| `ALREADY_LOGGED_IN` | Không cho phép đổi danh tính bằng vé trên một kết nối đã xác thực. |

Vé chỉ được dùng sau khi server gỡ socket cũ và trước mốc 120 giây kể từ lúc đó. Kết thúc hiển thị kết quả, hủy ván, đăng xuất và thay phiên đều thu hồi vé tương ứng. Web không lưu vé qua tải lại trang. Nếu mất mạng trước khi nhận vé, đăng nhập lại bằng tài khoản cũ. Mã đóng `4001` dừng tự nối.

## Giai đoạn 6 · Avatar

Trong sảnh, client gửi mã hình đại diện bằng WebSocket. Server lấy tài khoản từ phiên và lưu một số nguyên từ 1 đến 10 bằng luồng xử lý SQLite. Danh sách hình nằm trong [portraits.js](../web/js/portraits.js).

```json
{"v":1,"id":"a1","type":"profile.avatar","data":{"avatar":8}}
```

```json
{"v":1,"id":"a1","type":"ok","data":{"userId":42,"username":"MinhAnh","avatar":8}}
```

- `auth.login` và `auth.me` trả thêm `data.avatar` khi người dùng đã lưu lựa chọn.
- `room.state`, `game.state` và `game.result` có thể có `hostAvatar` và `players[].avatar`. Với tài khoản chưa chọn, server bỏ qua các trường này và web dùng `1 + (userId - 1) % 10`. Chat tra hình theo `senderId` trong phòng. Avatar độc lập với vai bí mật.
- Chưa đăng nhập nhận `NOT_AUTHENTICATED`. Đã vào phòng hoặc đang chơi nhận `ALREADY_IN_ROOM`. Gửi mã ngoài khoảng, sai kiểu hoặc thêm trường khác nhận `INVALID_COMMAND`. Đợi `ok` trước lệnh tiếp theo để tránh `AUTH_PENDING`.
- Chạy `make test-ui` để kiểm tra quyền, lưu lựa chọn qua lần khởi động lại và đồng bộ giữa quản trò với năm người chơi.

## Giai đoạn 5.4 · Bỏ phiếu và kết quả

Server cấp `"VOTE"` trong `self.actions` cho người đang sống ở pha `VOTE`. Client lấy mã ván và mã pha từ trạng thái mới nhất. Mỗi yêu cầu có đúng ba trường trong `data`.

```json
{"v":1,"id":"v1","type":"game.vote","data":{"gameId":"g0123456789abcdef","phaseId":5,"targetId":42}}
```

`targetId` là ID người khác còn sống trong cùng ván. Gửi lại để đổi hoặc dùng `targetId: 0` để rút phiếu đã bỏ. Phiếu hợp lệ nhận `ok` chứa `{"accepted":true}` rồi cả phòng nhận `game.votes` sau mỗi lần chọn, đổi hoặc rút. `game.state` khi đồng bộ lại chứa `ballot` công khai và `self.choice` riêng nếu đã chọn. Đăng nhập lại trước hạn vẫn thấy phiếu đã chọn.

Trường lạ trả `INVALID_COMMAND`. Mã ván, pha cũ hoặc quá hạn trả `STALE_PHASE`. Quản trò, người chết hoặc người chơi gửi phiếu ngoài pha bỏ phiếu nhận `FORBIDDEN`. Mục tiêu sai, tự chọn hoặc rút khi chưa có phiếu trả `INVALID_TARGET`. Khi đang ở phòng chờ, server trả `NO_GAME`.

Khi chuyển sang `RESOLVE`, `game.state.data.voteResult` chứa số phiếu theo từng mục tiêu nhận ít nhất một phiếu. Ví dụ sau khi loại người chơi số 42.

```json
{"status":"ELIMINATED","required":3,"counts":[{"id":41,"votes":2},{"id":42,"votes":3}],"eliminatedId":42}
```

`TIE` là hòa ở mức cao nhất, `NO_VOTES` là không có phiếu. `INSUFFICIENT` là có một người dẫn đầu nhưng thiếu phiếu. Chỉ `ELIMINATED` có `eliminatedId`. Người bị loại có `alive: false` và không được tính vào `deaths` của đêm trước. Mảng `voteHistory` công khai lựa chọn cuối của từng ghế.

Khi ván đã phân thắng thua, sau `DAWN` hoặc `RESOLVE` server chuyển sang `FINISHED`. Lúc này `game.result` thay cho `game.state`, kể cả khi đồng bộ bằng `state.get` hoặc đăng nhập lại. Dữ liệu có cùng mã ván, mã phòng, số vòng, đồng hồ, thông tin quản trò và danh sách ghế. Bổ sung `winner` bằng `VILLAGE`, `WOLVES` hoặc `DRAW` và `players[].role`. Nếu kết thúc sau bỏ phiếu thì giữ cả `voteResult`. `self` chỉ có ID và mảng hành động rỗng. Lịch sử kỹ năng và chat Sói vẫn giữ kín.

Sau 15 giây (6 giây nếu thử nhanh) server gửi `room.state` nếu quản trò còn kết nối hoặc `room.closed` nếu quản trò vắng mặt. Ván tiếp theo có `gameId` mới.

## Giai đoạn 5.3 · Hành động và chat riêng ban đêm

Web lấy `gameId`, `phaseId` và `self.actions` từ `game.state` mới nhất. `targetId` là ID tài khoản, không phải số ghế. Mọi lệnh phải có đúng các trường quy định. Ví dụ một Sói chọn người chơi 45.

```json
{"v":1,"id":"n1","type":"game.action","data":{"gameId":"g0123456789abcdef","phaseId":1,"action":"WOLF_PICK","targetId":45}}
```

| Pha | Lệnh trong `action` | Phạm vi |
|---|---|---|
| `NIGHT` | `WOLF_PICK` | Sói chọn một người còn sống ngoài bầy. Hòa phiếu thì máy chủ chọn ngẫu nhiên giữa các mục tiêu dẫn đầu khi hết giờ. |
| `NIGHT` | `SEER_CHECK` | Tiên Tri soi một người khác còn sống. |
| `NIGHT` | `GUARD` | Bảo Vệ chọn người còn sống, có thể tự chọn, trừ mục tiêu đêm liền trước. |
| `WITCH` | `HEAL` | Phù Thủy còn bình cứu chỉ được chọn `self.victimId`. |
| `WITCH` | `POISON` | Phù Thủy còn bình độc chọn một người khác còn sống. |
| Cùng pha đã chọn | `CANCEL` | Hủy lựa chọn đang chờ, dùng `targetId: 0`. |

Server lấy người gửi từ phiên, kiểm tra ván, pha và thời hạn rồi kiểm tra quyền. Người chơi đã chết và quản trò không thể hành động. Trường thừa hoặc sai kiểu trả `INVALID_COMMAND`. Sai mã ván, mã pha hoặc quá hạn trả `STALE_PHASE`. Sai quyền trả `FORBIDDEN`. Mục tiêu không hợp lệ trả `INVALID_TARGET`. Lệnh lỗi giữ nguyên lựa chọn trước.

Lệnh thành công trả `ok` với `{"accepted":true}` rồi gửi riêng `game.state` cho người gửi. `self.choice` chứa `action` và `targetId` cho đến khi hủy hoặc chốt. Khi qua pha, chỉ Tiên Tri nhận `self.checks` (tối đa 32 kết quả), chỉ Bảo Vệ nhận `self.lastGuardId` nếu có. Chỉ Phù Thủy có `self.healLeft` và `self.poisonLeft`. `self.victimId` chỉ tồn tại trong `WITCH` khi Phù Thủy sống, còn bình cứu và có người cần cứu.

Khi tới `DAWN`, server cập nhật `players[].alive` và công bố `data.deaths` là mảng ID theo số ghế, có thể rỗng. Giữ mảng này tới hết `RESOLVE` để người đăng nhập lại thấy kết quả. Không kèm vai, nguyên nhân hay thứ tự hành động.

Khi chốt `NIGHT`, nếu không có phiếu hợp lệ thì không có cú cắn. Với tỷ số 1–1, mỗi mục tiêu có xác suất 50%. Máy chủ chốt một lần trước khi xét Bảo Vệ. Chặn hoặc cứu thành công không làm Sói đổi mục tiêu. `state.get` và nối lại chỉ đọc kết quả đã chốt. Quy tắc `TIE` của `game.vote` ban ngày vẫn giữ nguyên.

### Kênh Sói

```json
{"v":1,"id":"n2","type":"chat.send","data":{"text":"Mình chọn ghế 05.","gameId":"g0123456789abcdef","phaseId":1}}
```

Khi chơi, web luôn gửi kèm `gameId` và `phaseId`. Trong `NIGHT` và `WITCH`, hai trường này bắt buộc. Tin nhắn quá hạn không được chuyển sang kênh công khai. Server chỉ gửi `chat.message` có `data.channel = "WOLVES"` đến các Sói đang sống và kết nối trong phòng, kể cả người gửi. Trong `DISCUSS` và `VOTE`, người sống gửi được tin công khai, mọi thành viên cùng phòng đều đọc được. Để hỗ trợ client cũ, hai pha này vẫn nhận `{"text":"..."}`. Phòng chờ chỉ nhận `text`. Server từ chối kênh do client tự khai. Không phát lại lịch sử tin nhắn khi đăng nhập lại.

## Giai đoạn 5.1 và 5.2 · Bắt đầu ván và đồng hồ

Ba lệnh dưới đây yêu cầu đăng nhập và `data` rỗng. Gửi mỗi object trong một thông điệp WebSocket riêng.

```json
{"v":1,"id":"g1","type":"game.start","data":{}}
```

| Lệnh | Phản hồi và sự kiện |
|---|---|
| `game.start` | Chỉ quản trò khi có 5–10 người chơi đang kết nối. Nhận `ok` chứa `gameId`, sau đó mỗi thành viên nhận `game.state` riêng. Bắt đầu ở `NIGHT`, `round=1`, `phaseId=1`. |
| `state.get` | Trả `ok` rồi gửi riêng `game.state` hoặc `game.result` nếu đã sang `FINISHED`. |
| `game.stop` | Chỉ quản trò có thể hủy ván khi chưa có kết quả. Các thành viên nhận `room.state`. Khi đã có kết quả, trả `GAME_OVER`. |

Sự kiện `game.state` được gửi khi bắt đầu, đổi pha, mất kết nối hoặc trở lại ván. Khi đăng nhập lại trong ván, `auth.login` trả thêm `inGame: true` trong `data` của `ok` rồi server gửi `game.state` hoặc `game.result`. Người xem nhận `self` theo ID tài khoản. Ví dụ quản trò nhận `{"id":31,"actions":[]}`, Sói số 42 có đồng đội số 47 nhận `{"id":42,"role":"WEREWOLF","wolfIds":[47],"actions":[]}`. Sói duy nhất nhận `wolfIds: []`. Người khác không có trường này.

`durationMs` là thời lượng toàn pha, `remainingMs` là thời gian còn lại lúc server tạo thông điệp. Web đếm từ mốc nhận bằng `performance.now()`, đợi server chuyển pha và gọi `state.get` khi tab hiện lại. Đồng hồ hiển thị có thể lệch một chút theo độ trễ mạng. Mọi quyết định về hạn đều nằm ở C Server.

Lỗi gồm `NOT_ENOUGH_PLAYERS` khi thiếu người, `FORBIDDEN` khi người chơi tự bắt đầu hoặc dừng, `NO_GAME` khi chưa có ván và `GAME_IN_PROGRESS` khi bắt đầu lần nữa, tham gia, rời, mời hoặc loại giữa ván. Gửi tin khi kênh đóng hoặc không đủ quyền trả `CHAT_CLOSED`.

## Giai đoạn 4 · Sảnh, phòng và chat

Sau khi đăng nhập, [room.js](../web/js/room.js) sử dụng lại WebSocket đang có. Mỗi lệnh nhận `ok` hoặc `error` kèm ID yêu cầu. Sự kiện do server đẩy không có ID. Chỉ tài khoản đã đăng nhập được dùng các lệnh này.

| Lệnh | Trường trong data | Kết quả |
|---|---|---|
| `room.list` | `{}` | Nhận `rooms` và đăng ký nhận `lobby.state` khi sảnh thay đổi. Mỗi mục có `code`, `hostName`, `count`, `capacity`. Khi vào phòng, server dừng gửi danh sách. |
| `room.create` | `{}` | Trả `code`, gán người gửi làm quản trò rồi gửi `room.state`. |
| `room.join` | `code` | Chọn ghế trống có số nhỏ nhất, trả `seat` và phát `room.state`. Mã 4 ký tự không phân biệt hoa thường. |
| `room.invite` | `username` | Gửi riêng `room.invited` chứa `code` và `hostName`. Chấp nhận dùng `room.join`. Từ chối chỉ ẩn lời mời. |
| `room.kick` | `targetId` | Chỉ quản trò được loại người cùng phòng. Người đó nhận `room.removed`, thành viên còn lại nhận `room.state`. Không cấm vào lại. |
| `room.leave` | `{}` | Người chơi trả ghế. Quản trò rời thì thành viên còn lại nhận `room.closed`. Khi về sảnh, client gửi lại `room.list`. |
| `chat.send` | `text` | Phát `chat.message` cho cả phòng, gồm quản trò và người gửi. Chỉ server gắn danh tính từ phiên. |

Ví dụ lệnh và sự kiện sau phản hồi thành công, mỗi object là một thông điệp riêng.

```json
{"v":1,"id":"r5","type":"chat.send","data":{"text":"Chào cả làng 🐺"}}
```

```json
{"v":1,"type":"chat.message","data":{"code":"M7K2","senderId":41,"username":"An_01","text":"Chào cả làng 🐺"}}
```

Tin nhắn dài 1–300 điểm mã Unicode, không chỉ gồm dấu cách và không chứa ký tự điều khiển ASCII. Tối đa 8 tin trong mỗi cửa sổ 5 giây theo kết nối. Lỗi thường gặp gồm `INVALID_MESSAGE`, `CHAT_RATE_LIMITED`, `FORBIDDEN`, `NOT_IN_ROOM`, `ALREADY_IN_ROOM`, `ROOM_NOT_FOUND`, `ROOM_FULL`, `PLAYER_BUSY`, `PLAYER_OFFLINE`, `INVALID_TARGET`. Một người chỉ thuộc một phòng. Lời mời không giữ ghế hoặc cấp thêm quyền.

## Giai đoạn 3 · Tài khoản

Trang [đăng nhập](../web/index.html) mở WebSocket tại `/ws`. Sau `hello`, client gửi lệnh có `v: 1`, `id` là chuỗi 1–64 byte, `type` và `data`. Server trả `ok` hoặc `error` cùng ID. Client không gửi ID người dùng để tự xác nhận danh tính.

| Lệnh | Dữ liệu gửi | Dữ liệu trả khi thành công |
|---|---|---|
| `auth.register` | `username`, `password` | `{}`, cần đăng nhập sau đăng ký |
| `auth.login` | `username`, `password` | `userId`, `username` |
| `auth.me` | `{}` | `userId`, `username` của phiên hiện tại |
| `auth.logout` | `{}` | `{}`, phiên bị xóa, socket vẫn mở |

Ví dụ truy vấn phiên và phản hồi trên cùng kết nối, mỗi object là một thông điệp riêng.

```json
{"v":1,"id":"3","type":"auth.me","data":{}}
```

```json
{"v":1,"id":"3","type":"ok","data":{"userId":1,"username":"Soi_03"}}
```

Tên tài khoản gồm 3–24 ký tự thuộc `[A-Za-z0-9_]`, không phân biệt hoa thường. Mật khẩu dài 8–128 điểm mã Unicode. Server từ chối trường lạ, tên sai, mật khẩu sai độ dài hoặc tên trùng với `INVALID_COMMAND`, `INVALID_USERNAME`, `INVALID_PASSWORD` hoặc `USERNAME_TAKEN`. Sai thông tin đăng nhập trả `INVALID_CREDENTIALS`.

Trong lúc chờ kết quả, yêu cầu tài khoản tiếp theo nhận `AUTH_PENDING`. Giới hạn đăng ký và đăng nhập là 8 lượt mỗi kết nối và 12 lượt mỗi tên trong cửa sổ 60 giây. Bảng giới hạn tên trong RAM lưu 128 mục, thay mục cũ nhất khi đầy. Vượt giới hạn trả `RATE_LIMITED`, hàng đợi đầy trả `SERVER_BUSY`. Lỗi xử lý tài khoản trả `STORAGE_ERROR`.

Một kết nối chỉ có một phiên. Đăng nhập hoặc đăng ký khi đang có phiên trả `ALREADY_LOGGED_IN`. Truy vấn phiên hay đăng xuất khi chưa xác thực trả `NOT_AUTHENTICATED`. Đăng nhập ở kết nối mới thành công sẽ đóng kết nối cũ của cùng tài khoản với mã 4001. Mất kết nối hoặc khởi động lại server cần đăng nhập lại.

## Phạm vi đã chạy được ở giai đoạn 2

Chạy `make run` tại thư mục gốc và mở `http://localhost:8080/test.html`. Trang thực tế ở [web/js/socket.js](../web/js/socket.js) tự kết nối đến `/ws`. C Server gửi `hello` ngay sau HTTP 101. Để thử kết nối, client gửi một text message chứa đúng một lệnh JSON như sau.

```json
{"v":1,"id":"1","type":"echo","data":{"text":"Xin chào Ma Sói 🐺"}}
```

Server trả nguyên thông điệp cho chính kết nối đó. `id` là chuỗi 1–64 byte, `data.text` là chuỗi. Giới hạn 16 KiB tính trên toàn bộ JSON UTF-8. JSON sai trả `INVALID_JSON`. Lệnh sai kiểu, thiếu trường hoặc chưa hỗ trợ trả `INVALID_COMMAND`. Client trình duyệt phải có Origin trùng với địa chỉ HTTP của trang. Chỉ trên listener cục bộ, client dòng lệnh có thể bỏ qua Origin.

Các ví dụ dưới đây minh họa giao thức chung. Mỗi phòng chỉ có một ván tại một thời điểm.

## 1. Trình duyệt kết nối trực tiếp với C Server

JavaScript trong trang web dùng [WebSocket API](https://developer.mozilla.org/en-US/docs/Web/API/WebSocket/WebSocket). WebSocket chạy trên TCP và bổ sung bước bắt tay HTTP cùng định dạng frame theo [RFC 6455](https://www.rfc-editor.org/rfc/rfc6455.html). Server echo TCP thuần ở giai đoạn 1 chưa thể nói chuyện với trình duyệt qua API này.

```mermaid
sequenceDiagram
    participant B as Trình duyệt Windows
    participant C as C Server trong WSL
    participant G as Phòng và ván trong C
    B->>C: GET / và các tệp web
    C-->>B: 200 OK, HTML, CSS, JS
    B->>C: Mở TCP và gửi GET /ws với Upgrade
    C-->>B: 101 Switching Protocols
    C-->>B: hello
    B->>C: auth.login
    C-->>B: ok với userId
    B->>C: room.join với mã phòng
    C->>G: Kiểm tra phiên và ghế
    G-->>C: Cập nhật phòng
    C-->>B: ok và room.state
    Note over C,G: Sau khi quản trò bắt đầu ván
    C-->>B: game.state riêng cho người xem
    B->>C: game.action
    C->>G: Kiểm tra pha, vai, mục tiêu và hạn
    C-->>B: ok hoặc error
    G-->>C: Hết giờ, giải quyết pha
    C-->>B: game.state mới, đã lọc
```

### Phía web

Ví dụ dưới đây minh họa lớp giao tiếp của trang được phục vụ từ `http://localhost:8080/`. Các hàm `renderState`, `showError` và `setConnected` thuộc giao diện sẽ triển khai sau.

```js
const scheme = location.protocol === "https:" ? "wss:" : "ws:";
const socket = new WebSocket(scheme + "//" + location.host + "/ws");
let sequence = 0;

function sendCommand(type, data) {
  if (socket.readyState !== WebSocket.OPEN) {
    throw new Error("Chưa kết nối tới server");
  }
  const id = String(++sequence);
  socket.send(JSON.stringify({ v: 1, id, type, data }));
  return id;
}

socket.addEventListener("open", () => setConnected(true));
socket.addEventListener("close", () => setConnected(false));
socket.addEventListener("message", ({ data }) => {
  const msg = JSON.parse(data);
  if (msg.type === "error") showError(msg.id, msg.data.code);
  if (msg.type === "room.state" || msg.type === "game.state" || msg.type === "game.result") {
    renderState(msg.type, msg.data);
  }
});

// Gọi khi người đã đăng nhập nhấn nút vào phòng
function joinRoom(code) {
  return sendCommand("room.join", { code });
}
```

Sự kiện `open` chỉ cho biết WebSocket đã kết nối. Trình duyệt đợi đăng nhập thành công trước khi vào phòng. Khi mất kết nối, khóa thao tác, kết nối lại và xác thực lại trước khi thay toàn bộ trạng thái bằng bản mới. Không tự gửi lại phiếu hoặc hành động của pha cũ.

### Phía C

1. Chờ đủ header kết thúc bằng `\r\n\r\n`, giới hạn 8 KiB và thời gian chờ 5 giây. Phân biệt GET tệp tĩnh với GET `/ws`. Kiểm tra HTTP/1.1, `Host`, `Origin` theo danh sách cho phép, `Upgrade: websocket`, token `Upgrade` trong `Connection`, phiên bản 13 và khóa Base64 hợp lệ giải mã thành 16 byte. So khớp tên header không phân biệt hoa thường.
2. Ghép **chuỗi khóa gốc** đã bỏ khoảng trắng hai đầu với GUID chuẩn `258EAFA5-E914-47DA-95CA-C5AB0DC85B11`. Dùng OpenSSL EVP tính SHA-1, rồi Base64 của 20 byte kết quả để tạo `Sec-WebSocket-Accept`. SHA-1 ở đây chỉ dùng cho bước bắt tay quy định trong RFC.
3. Trả HTTP 101 kèm `Upgrade: websocket`, `Connection: Upgrade` và `Sec-WebSocket-Accept`. Kết thúc header bằng dòng trống. Không thương lượng nén hay giao thức con ở bản đầu. Sau nâng cấp, phần dữ liệu còn lại trong bộ đệm được xử lý theo WebSocket.
4. Đọc FIN, RSV, opcode, MASK, độ dài 7/16/64 bit theo thứ tự mạng và khóa mask. Kiểm tra độ dài và giới hạn trước khi cấp phát. Client bắt buộc mask, server gửi không mask. Ghép các frame tiếp nối đến FIN. Xử lý cả ping/pong hoặc close xen giữa các mảnh. Frame điều khiển phải có FIN và tối đa 125 byte.
5. Một thông điệp text UTF-8 hoàn chỉnh chứa đúng một object JSON. Tối đa 16 KiB cho toàn bộ thông điệp từ client, kể cả khi phân mảnh. Phản hồi ping bằng pong cùng payload. Khi nhận close hợp lệ, gửi close đáp lại nếu chưa gửi và đóng sau khi ghi xong hoặc hết hạn.

Lỗi frame vi phạm giao thức dùng close 1002, binary không hỗ trợ dùng 1003, UTF-8 sai dùng 1007, vượt giới hạn dùng 1009. JSON sai hoặc lệnh không được phép trả lỗi ứng dụng. Không đánh đồng ranh giới `recv()`, frame WebSocket và thông điệp JSON.

**Mốc kiểm thử RFC** — khóa mẫu `dGhlIHNhbXBsZSBub25jZQ==` phải cho `Sec-WebSocket-Accept` bằng `s3pPLMBiTxaQ9kYGzzhZRbK+xOo=`.

## 2. Hợp đồng JSON

Mỗi lệnh có `v` là phiên bản, `id` là chuỗi duy nhất trong kết nối, `type` là tên lệnh, `data` là object. Phản hồi `ok` hoặc `error` mang cùng `id`. Sự kiện chủ động từ server bỏ `id`. Một `ok` cho hành động chỉ xác nhận đã ghi nhận lựa chọn. Kết quả được tính khi chốt pha.

| Lệnh từ web | Trường trong data | Điều kiện và tác dụng |
|---|---|---|
| `auth.register`, `auth.login` | `username`, `password` | Đăng ký xong cần đăng nhập. Đăng nhập thành công gắn `userId` với kết nối. |
| `room.create` | Không có | Tạo mã phòng, người gửi làm quản trò. |
| `room.join` | `code` | Vào phòng chờ còn ghế, kể cả khi bấm nhận lời mời. |
| `room.settings` | `night`, `witch`, `discuss`, `vote`, `revealOnDeath` | Quản trò cập nhật luật trước khi bắt đầu ván. |
| `room.invite` | `username` | Quản trò gửi `room.invited` chứa mã phòng đến đúng tài khoản. |
| `room.kick` | `targetId` | Quản trò loại một người khỏi phòng chờ. Người đó nhận `room.removed`. |
| `room.leave` | Không có | Rời phòng chờ. Khi quản trò rời, người còn lại nhận `room.closed`. |
| `game.start` | Không có | Quản trò, phòng chờ, đủ 5–10 người chơi. |
| `chat.send` | `text`, thêm `gameId` và `phaseId` khi chơi | Server tự chọn kênh và người nhận theo pha, vai, tình trạng sống. |
| `game.action` | `gameId`, `phaseId`, `action`, `targetId` | Nhận `WOLF_PICK`, `GUARD`, `SEER_CHECK`, `HEAL`, `POISON` hoặc `CANCEL` theo đúng vai và pha. |
| `game.vote` | `gameId`, `phaseId`, `targetId` | Mỗi người sống có một phiếu trong pha VOTE. |
| `game.skip` | `gameId`, `phaseId`, `agree` | Đồng ý hoặc rút ý kiến bỏ qua thảo luận. |
| `chat.dead` | `gameId`, `phaseId`, `text` | Chỉ người chết trong ván khi phòng cho phép. |
| `state.get` | Không có | Xin lại bản trạng thái được phép xem, ví dụ khi tab hoạt động trở lại. |

Trường `targetId` là ID tài khoản trong cùng phòng, số ghế chỉ dùng để hiển thị. Danh tính người gửi lấy từ phiên. Từ chối trường lạ như `actorId`, `role`, `isHost`, `winner` trong lệnh chơi. Không nhận thời điểm do client tự khai để phân xử lệnh đến muộn.

### Ví dụ xuyên suốt

Sau khi bắt tay, server báo phiên bản.

```json
{"v":1,"type":"hello","data":{"maxMessageBytes":16384}}
```

Sau đăng nhập, người chơi gửi lệnh vào phòng. Đối với mọi lệnh, hai chiều truyền là các thông điệp riêng.

```json
{"v":1,"id":"2","type":"room.join","data":{"code":"M7K2"}}
```

```json
{"v":1,"id":"2","type":"ok","data":{"seat":1}}
```

Server phát `room.state` cho các thành viên. Ví dụ khi người đầu tiên vừa vào phòng chờ.

```json
{
  "v": 1, "type": "room.state",
  "data": {
    "code": "M7K2", "hostId": 31, "hostName": "QuanTro", "capacity": 10,
    "players": [{"id": 41, "seat": 1, "name": "An_01", "online": true}]
  }
}
```

Sau khi đủ người và bắt đầu ván, đây là bản `game.state` dành cho An. Mỗi lần chuyển pha, server gửi lại trạng thái cho từng người. `phaseId` tăng khi đổi pha trong ván. `gameId` thay đổi khi bắt đầu ván mới.

```json
{
  "v": 1, "type": "game.state",
  "data": {
    "code": "M7K2", "hostId": 31, "hostName": "QuanTro", "hostOnline": true,
    "capacity": 10, "gameId": "g0123456789abcdef",
    "round": 1, "phase": "NIGHT", "phaseId": 1, "durationMs": 30000, "remainingMs": 29860,
    "players": [
      {"id": 41, "seat": 1, "name": "An_01", "alive": true, "online": true},
      {"id": 42, "seat": 2, "name": "Binh", "alive": true, "online": true},
      {"id": 43, "seat": 3, "name": "Chi", "alive": true, "online": true},
      {"id": 44, "seat": 4, "name": "Duy", "alive": true, "online": true},
      {"id": 45, "seat": 5, "name": "Ha_05", "alive": true, "online": true}
    ],
    "self": {"id": 41, "role": "SEER", "actions": ["SEER_CHECK"], "checks": []}
  }
}
```

### Ví dụ lệnh soi và kết quả

An chọn Bình và bấm **Soi**. Client gửi ý định.

```json
{"v":1,"id":"7","type":"game.action","data":{"gameId":"g0123456789abcdef","phaseId":1,"action":"SEER_CHECK","targetId":42}}
```

Nếu hợp lệ, server xác nhận riêng cho An.

```json
{"v":1,"id":"7","type":"ok","data":{"accepted":true}}
```

Khi hết pha NIGHT, chỉ bản trạng thái của An có thêm kết quả trong `data.self`. Đây là phần trích riêng của trường đó.

```json
{"id":41,"role":"SEER","actions":[],"checks":[{"round":1,"targetId":42,"role":"WEREWOLF"}]}
```

Nếu An gửi thêm một lệnh với `phaseId: 1` sau khi đã sang pha 2, server giữ nguyên kết quả và trả lỗi.

```json
{"v":1,"id":"8","type":"error","data":{"code":"STALE_PHASE"}}
```

### Phạm vi dữ liệu

| Dữ liệu | Người được nhận |
|---|---|
| `room.state`, danh sách ghế, kết nối, sống/chết, pha, thời gian | Thành viên cùng phòng, kể cả quản trò |
| `game.votes`, `ballot`, `voteHistory` | Cả phòng, kể cả quản trò và người đã chết |
| `players[].role` | Cả phòng khi người đó chết và bật công khai vai, hoặc khi ván kết thúc |
| `self.role` | Chủ ghế. Năm giá trị là `WEREWOLF`, `VILLAGER`, `SEER`, `WITCH`, `GUARD`. Quản trò chỉ có ID và danh sách hành động rỗng. |
| `self.wolfIds` | Sói, kể cả khi đã chết, giữ thông tin đồng đội đã biết |
| `chat.message` kênh Sói trong đêm | Sói còn sống |
| `self.wolfPicks` | Sói còn sống trong pha `NIGHT` |
| `chat.message` kênh `DEAD` | Chỉ người chết trong cùng ván |
| `game.skips` | Cả phòng |
| `self.checks`, thuốc còn lại, nạn nhân có thể cứu, mục tiêu đã bảo vệ | Từng vai tương ứng theo luật, không đưa vào danh sách ghế công khai |
| `chat.message` công khai | Thành viên cùng phòng |
| `game.result` với phe thắng hoặc hòa và bảng vai | Cả phòng sau khi kết thúc |

Tạo phần công khai bằng danh sách trường cho phép. Tạo phần `self` mới cho từng người nhận. Áp dụng cùng cách lọc khi đăng nhập lại hoặc nhận `state.get`. Xóa dữ liệu riêng trên web khi đổi tài khoản hoặc rời phòng. Khi có hành động bí mật, chỉ xác nhận riêng, tránh phát sự kiện cho cả phòng làm lộ thời điểm thao tác.

## 3. Kiểm thử nghiệm thu

| Tình huống | Kết quả phải đạt |
|---|---|
| Mở DevTools → Network → WS tại trang chủ | Thấy `/ws`, HTTP 101 và `hello`. Không có kết nối đến dịch vụ trung gian. |
| Chia header hoặc frame ra nhiều lần ghi TCP, gộp hai frame trong một lần ghi | Mỗi lệnh hoàn chỉnh chỉ được xử lý một lần và theo đúng thứ tự. |
| Gửi văn bản tiếng Việt phân mảnh, có ping xen giữa | Trả pong ngay, ghép đúng UTF-8 rồi xử lý JSON. |
| Gửi frame không mask, quá lớn hoặc sai UTF-8 | Đóng đúng kết nối với mã phù hợp. Những người khác vẫn chơi. |
| Client ngừng đọc, phòng khác đang đếm giờ | Hàng gửi bị giới hạn, phòng khác vẫn chuyển pha. |
| Quản trò gửi `WOLF_PICK`, Dân Làng gửi `SEER_CHECK` | Trả `FORBIDDEN`, không thay đổi ván. |
| Chọn người đã chết hoặc ngoài phòng, gửi lệnh cũ sau chuyển pha | Trả `INVALID_TARGET` hoặc `STALE_PHASE`. Không tiết lộ vai của mục tiêu. |
| So sánh thông điệp ở tab Tiên Tri, mục tiêu, quản trò và phòng khác | Chỉ Tiên Tri nhận lịch sử soi. Phòng khác không nhận bất kỳ dữ liệu nào của ván. |
| Mất mạng rồi đăng nhập lại giữa đêm | Trở về đúng ghế, nhận đúng dữ liệu riêng và thời gian còn lại. Kết nối cũ không còn quyền. |

**Giới hạn triển khai** — chỉ dùng tài khoản thử với HTTP/WS trên máy phát triển hoặc LAN tin cậy. Khi truyền thông tin đăng nhập qua mạng, dùng HTTPS và WSS với TLS trên C Server. Đặt danh sách Origin cụ thể, giới hạn tốc độ lệnh và độ dài chat, hiển thị chat qua `textContent`. Xem [hướng dẫn WebSocket của OWASP](https://cheatsheetseries.owasp.org/cheatsheets/WebSocket_Security_Cheat_Sheet.html).
