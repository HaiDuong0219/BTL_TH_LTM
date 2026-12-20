# 3. Ôn tập và thực hành bảo vệ IT4062

[Kiến thức và mã nguồn](01-kien-thuc-lap-trinh-mang.md) · [24 luồng chức năng](02-luong-hoat-dong-24-chuc-nang.md)

## 1. Bài nói mở đầu trong khoảng một phút

> Em xây dựng một máy chủ bằng C trên Linux. Mỗi trình duyệt tải giao diện bằng HTTP rồi mở WebSocket để trao đổi hai chiều. Máy chủ dùng poll để chờ nhiều kết nối cùng lúc. Các socket ở chế độ không chặn, mỗi kết nối có vùng giữ dữ liệu nhận và gửi dở. Khi một người nhắn tin, server đọc byte, ghép thông điệp, phân tích JSON, kiểm tra người gửi thuộc phòng nào rồi xếp tin vào từng kết nối cần nhận. Trình duyệt nhận sự kiện và cập nhật giao diện. Với vai trò bí mật, server dựng dữ liệu riêng theo từng người. Đồng hồ và quyền thao tác cũng được kiểm tra ở server. Em xin minh họa bằng hai cửa sổ và đối chiếu trực tiếp thông điệp với hàm C.

Vẽ ba hình chữ nhật gồm hai trình duyệt ở hai bên và tiến trình C ở giữa. Vẽ hai đường TCP riêng. Trong C ghi listener, bảng pollfd, Connection, Room, Game. Nối nhánh riêng từ luồng mạng sang worker và SQLite. Đặt tay lên đường tương ứng khi giải thích. Người nghe nên phân biệt được một kết nối, một tài khoản và một ghế.

## 2. Bộ câu hỏi từ cơ bản đến truy vấn sâu

Mỗi câu có một đáp án nói trước lớp. Khi được hỏi tiếp, mở liên kết ngay dưới và giải thích bằng giá trị cụ thể. Có thể che phần sau chữ **Đào sâu** để tự kiểm tra.

### A. Kết nối và vòng lặp

### 01. Tại sao chọn TCP cho game này?

**Nói ngắn.** Các thao tác như đăng nhập, chat và bỏ phiếu cần dữ liệu đúng thứ tự trên mỗi kết nối. WebSocket chạy trên luồng TCP của dự án và cho phép cả hai đầu chủ động gửi.

**Đào sâu.** TCP giao luồng byte có thứ tự hoặc báo lỗi. Nó không cho biết ranh giới JSON, không xác nhận người dùng đã đọc tin và không tự gửi lại hành động khi mở một kết nối khác. [server/net/websocket.c:138–192](../server/net/websocket.c#L138-L192) chịu trách nhiệm nhận frame. [server/room/room.c:35–43](../server/room/room.c#L35-L43) xác nhận ở cấp giao thức ứng dụng. Nếu mất kết nối sau khi bấm, nên kiểm tra trạng thái mới trước khi kết luận lệnh chưa chạy.

### 02. Socket, IP, port và fd khác nhau ở đâu?

**Nói ngắn.** IP và cổng định vị đầu mạng. Socket là đối tượng hệ điều hành dùng để giao tiếp. fd là số mà chương trình dùng để tham chiếu tới đối tượng đang mở.

**Đào sâu.** Hai máy cùng đến cổng 8080 vẫn khác cặp IP và cổng nguồn. Cùng một máy mở hai tab cũng có thể có hai cổng nguồn. Trong tiến trình, accept4 trả hai fd khác nhau. fd 7 trên máy B không cần trùng fd phía C. Mở [server/net/loop.c:27–58](../server/net/loop.c#L27-L58) và [server/net/loop.c:60–92](../server/net/loop.c#L60-L92), chỉ ra biến fd được tạo ở hai thời điểm khác nhau.

### 03. Vì sao cần cả bind, listen và accept4?

**Nói ngắn.** bind gắn địa chỉ cục bộ, listen chuyển sang lắng nghe, accept4 lấy một kết nối đã thiết lập ra khỏi hàng chờ và trả fd để trao đổi.

**Đào sâu.** Listener vẫn tồn tại sau khi nhận B. Lần sau listener có thể nhận C. Nếu đóng listener, không nhận được khách mới qua nó. Các socket đã nhận là đối tượng riêng. Tham số backlog của listen liên quan hàng đợi kết nối chờ nhận. Giới hạn ô client nằm trong vòng tìm chỗ của [server/net/loop.c:60–92](../server/net/loop.c#L60-L92).

### 04. Vì sao có htons, ntohs và inet_pton?

**Nói ngắn.** Hai hàm đầu đổi thứ tự byte cho số cổng 16 bit. inet_pton chuyển địa chỉ dạng chữ thành biểu diễn nhị phân.

**Đào sâu.** 8080 bằng 0x1F90. Trên mạng, byte 1F đứng trước 90. Trên máy little-endian, ghi trực tiếp số nguyên vào sin_port có thể đảo hai byte. [server/net/loop.c:35–54](../server/net/loop.c#L35-L54) dùng htons khi dựng địa chỉ và ntohs đọc lại cổng thật sau getsockname. Truyền cổng 0 hữu ích khi test song song vì kernel chọn cổng còn trống.

### 05. Có một luồng cho từng người chơi không?

**Nói ngắn.** Một luồng mạng quản lý các kết nối bằng poll. Dự án có thêm worker xử lý tài khoản.

**Đào sâu.** [server/net/loop.c:193–227](../server/net/loop.c#L193-L227) duyệt bảng fd, xử lý các client, kết quả worker và khách mới. [server/auth/worker.c:22–46](../server/auth/worker.c#L22-L46) xử lý việc có thể tốn thời gian. Nếu có 60 client, chương trình không cần tạo 60 luồng mạng. Không gọi toàn bộ chương trình là đơn luồng.

### 06. poll nhận gì, trả gì?

**Nói ngắn.** Nó nhận mảng pollfd, số phần tử cần xét và thời gian chờ tối đa. Nó trả số phần tử có revents khác 0, trả 0 khi hết thời gian hoặc -1 khi có lỗi.

**Đào sâu.** events là điều ứng dụng quan tâm, revents là kết quả kernel báo. Một fd có thể có nhiều bit nhưng chỉ tính một phần tử. Kiểm tra bằng phép AND bit. Bỏ qua fd âm. Ở [server/net/loop.c:193–211](../server/net/loop.c#L193-L211), EINTR khiến vòng lặp tính lại hạn và hỏi lại. Hết thời gian không đồng nghĩa người chơi mất mạng.

### 07. poll đã báo sẵn sàng, sao vẫn cần non-blocking?

**Nói ngắn.** poll giúp chọn socket đáng xử lý. Non-blocking bảo vệ luồng mạng khi thao tác cụ thể chưa thể hoàn thành ngay.

**Đào sâu.** Listener báo có một khách. Lần accept4 đầu lấy được khách đó. Lần thứ hai có thể không còn ai. Nếu chặn tại đây, các phòng khác phải chờ khách kế tiếp. [server/net/loop.c:60–82](../server/net/loop.c#L60-L82) dừng khi EAGAIN. Với socket người chơi, [server/net/connection.c:59–62](../server/net/connection.c#L59-L62) phân biệt lỗi tạm thời để giữ tiến độ.

### 08. Vì sao không bật POLLOUT liên tục?

**Nói ngắn.** Nhiều socket thường ghi được. Luôn theo dõi ghi khi không có dữ liệu có thể làm poll trả ngay liên tục và tốn CPU.

**Đào sâu.** [server/net/connection.c:46–57](../server/net/connection.c#L46-L57) ưu tiên ghi khi sent nhỏ hơn length, bình thường quay lại đọc. TLS có thể đòi hướng chờ khác. [server/net/loop.c:195–204](../server/net/loop.c#L195-L204) tính lại cho mọi client vì một lệnh của B có thể xếp tin cho C dù C đang im lặng.

### 09. So sánh poll với select và epoll thế nào?

**Nói ngắn.** poll cho theo dõi mảng fd và cờ sự kiện rõ ràng, phù hợp giới hạn hiện tại. select dùng tập fd. epoll trên Linux duy trì tập quan tâm trong kernel và trả danh sách sự kiện sẵn sàng.

**Đào sâu.** [server/net/loop.c:95–113](../server/net/loop.c#L95-L113) và [server/net/loop.c:193–204](../server/net/loop.c#L193-L204) quét các ô cả khi ít client hoạt động. Chi phí quét tăng theo kích thước bảng. Muốn đánh giá thay đổi cơ chế phải đo cùng tải, cả thời gian JSON, gửi và độ trễ. Dự án không có số đo so sánh ba cơ chế.

### B. Dữ liệu trên đường truyền

### 10. Một lần send có bằng một lần recv không?

**Nói ngắn.** Không. Hai lần gửi có thể đến chung, một lần gửi có thể phải đọc nhiều lần.

**Đào sâu.** Hãy vẽ frame A 8 byte và B 6 byte. Nếu lần đầu recv được 3 byte, còn thiếu 5 byte A. Lần sau được 11 byte thì đủ A và cả B. [server/net/connection.c:65–82](../server/net/connection.c#L65-L82) giữ phần chưa tiêu thụ, [server/net/connection.c:125–127](../server/net/connection.c#L125-L127) gọi lại parse_input khi gửi xong dù kernel không báo đọc mới.

### 11. recv trả 0 khác -1 như thế nào?

**Nói ngắn.** Khi yêu cầu đọc số byte dương trên TCP, 0 báo đầu kia kết thúc luồng gửi. Với -1 phải xem errno.

**Đào sâu.** [server/net/connection.c:84–105](../server/net/connection.c#L84-L105) xử lý EINTR, EAGAIN và EWOULDBLOCK bằng nhánh tạm hoãn có xét POLLHUP. Trường hợp đóng thì [server/net/loop.c:105–111](../server/net/loop.c#L105-L111) tách tài khoản khỏi phòng, giải phóng SSL, đóng fd, đặt ô -1 và xóa dữ liệu kết nối. Số 0 từ poll có nghĩa khác số 0 từ recv.

### 12. Gửi 1.000 byte nhưng send trả 300 thì làm gì?

**Nói ngắn.** Lưu đã gửi 300, lần sau bắt đầu tại buffer cộng 300 với 700 byte còn thiếu.

**Đào sâu.** [server/net/connection.c:109–130](../server/net/connection.c#L109-L130) dùng sent và length. Nếu lần sau EAGAIN, giữ nguyên sent. Nếu gửi lại 1.000 byte, đầu nhận bị lặp 300 byte. MSG_NOSIGNAL ngăn tín hiệu SIGPIPE từ lần gửi làm dừng tiến trình, hàm vẫn có thể báo lỗi. Trả về thành công cho biết phía cục bộ đã nhận byte để gửi.

### 13. Người nhận chậm có làm đầy RAM không?

**Nói ngắn.** Mỗi kết nối dùng vùng đệm có kích thước hữu hạn. Ghi dở được giữ lại. Nếu không thể xếp thêm frame thì chuyển sang đóng.

**Đào sâu.** [server/net/websocket.c:47–58](../server/net/websocket.c#L47-L58) thử tận dụng lại phần đã gửi bằng memmove. Hai vùng có thể chồng lên nhau. Nếu vẫn vượt sức chứa thì đặt CLOSING. Đây là đánh đổi để giới hạn bộ nhớ, có thể làm client chậm phải kết nối lại. Không hứa lưu tin vô hạn cho máy offline.

### 14. Tại sao web cần cả HTTP và WebSocket?

**Nói ngắn.** HTTP tải tài nguyên ban đầu và thực hiện yêu cầu nâng cấp. WebSocket giữ kênh hai chiều để server đẩy tin khi có thay đổi.

**Đào sâu.** [web/js/auth.js:155–163](../web/js/auth.js#L155-L163) mở /ws. [server/net/websocket.c:27–40](../server/net/websocket.c#L27-L40) ghi 101 rồi frame hello. Trong Network, 200 của index chứng minh lấy được trang, 101 xác nhận nâng cấp, hello chứng minh tầng ứng dụng đã bắt đầu, ok đăng nhập mới xác nhận danh tính.

### 15. WebSocket bổ sung gì lên TCP?

**Nói ngắn.** Quy tắc bắt tay, cấu trúc frame, loại dữ liệu, phân mảnh và khung điều khiển.

**Đào sâu.** [server/net/websocket.c:138–192](../server/net/websocket.c#L138-L192) đọc cờ kết thúc, opcode, độ dài và mask. Một thông điệp có thể qua nhiều frame. Một frame cũng có thể qua nhiều lần recv. Frame text hoàn chỉnh mới được xử lý như JSON. 0x81 là FIN bằng 1 và opcode text bằng 1. Mặt nạ từ client không bảo mật nội dung như TLS.

### 16. JSON do ai định nghĩa, thư viện nào đọc?

**Nói ngắn.** Dự án quy ước v, id, type, data. JavaScript dùng JSON.stringify và JSON.parse. C dùng Jansson.

**Đào sâu.** [server/protocol/command.c:137–153](../server/protocol/command.c#L137-L153) dùng json_loadb với chiều dài rõ ràng, từ chối khóa trùng, json_unpack kiểm tra kiểu. JSON hợp cú pháp nhưng thiếu id vẫn có thể sai giao thức. Phản hồi lỗi không nhất thiết có id nếu bản thân yêu cầu không giải mã được. [server/room/room.c:23–33](../server/room/room.c#L23-L33) dùng json_dumpb theo chiều ngược lại.

### C. Từ một lần bấm đến các màn hình

### 17. Hãy chỉ đúng hàm giúp B chat với C.

**Nói ngắn.** B gọi send ở JS. Server nhận qua connection_process, đọc WebSocket, phân lệnh tới chat_send, gọi room_broadcast. C nhận sự kiện rồi gọi renderChat.

**Đào sâu.** Mở lần lượt [web/js/room.js:427–436](../web/js/room.js#L427-L436), [server/net/connection.c:84–107](../server/net/connection.c#L84-L107), [server/room/room.c:558–559](../server/room/room.c#L558-L559), [server/room/chat.c:74–82](../server/room/chat.c#L74-L82), [server/room/room.c:45–53](../server/room/room.c#L45-L53), [server/net/connection.c:109–130](../server/net/connection.c#L109-L130) và [web/js/room.js:194–208](../web/js/room.js#L194-L208). Chỉ ra chỗ lấy c->username, chỗ chọn từng socket và chỗ thêm hàng vào DOM. [Luồng 11](02-luong-hoat-dong-24-chuc-nang.md#luong-11) có minh họa đủ hai chiều.

### 18. Broadcast có phải cơ chế broadcast IP không?

**Nói ngắn.** Đây là gửi ở tầng ứng dụng bằng nhiều kết nối TCP riêng.

**Đào sâu.** [server/room/room.c:45–53](../server/room/room.c#L45-L53) gửi host và duyệt các ghế. Với 5 người chơi và 1 host đều kết nối, một tin phòng chờ hợp lệ tạo 6 sự kiện và một ok riêng cho người gửi. Không được suy ra có đúng 7 gói TCP, do một lần ghi có thể chứa nhiều frame và TCP có thể chia đoạn.

### 19. Vì sao phải gửi tin ngược lại chính người gửi?

**Nói ngắn.** Giao diện người gửi cũng vẽ từ sự kiện server đã kiểm tra, nên cùng một cách hiển thị áp dụng cho mọi người.

**Đào sâu.** [web/js/room.js:348–380](../web/js/room.js#L348-L380) xử lý phản hồi theo id. [web/js/room.js:389–390](../web/js/room.js#L389-L390) xử lý chat.message theo mã phòng. Nếu nhận ok mà không có chat.message, phần chat chưa có hàng mới. Khi bị lỗi trong phòng chờ, xem nhánh khôi phục ô nhập ở dòng 369.

### 20. Người chơi sửa JS để gửi lệnh quản trò thì sao?

**Nói ngắn.** Server kiểm tra phiên, phòng, quyền và pha trước khi đổi dữ liệu.

**Đào sâu.** [server/protocol/command.c:180–188](../server/protocol/command.c#L180-L188) yêu cầu user_id. [server/room/room.c:560–566](../server/room/room.c#L560-L566) và [server/room/room.c:584–599](../server/room/room.c#L584-L599) so kết nối với host. Khi bầu, [server/room/room.c:511–515](../server/room/room.c#L511-L515) lấy người bầu từ phiên, client chỉ khai mục tiêu. Ẩn nút giúp thao tác thuận tiện, ranh giới quyền nằm ở C.

### 21. Làm sao chứng minh vai trò thực sự bí mật?

**Nói ngắn.** So sánh nội dung game.state trên hai máy. Dữ liệu riêng được dựng theo người xem trước khi gửi.

**Đào sâu.** [server/game/view.c:5–24](../server/game/view.c#L5-L24) lọc phần công khai. [server/game/view.c:60–89](../server/game/view.c#L60-L89) chỉ lấy vai tương ứng, còn [server/game/view.c:200–206](../server/game/view.c#L200-L206) gọi riêng từng người. Tìm role trong players và self ở đầu ván. Không lấy ảnh chụp thẻ úp làm bằng chứng duy nhất. Quản trò không có quyền xem toàn bộ vai khi đang chơi.

### 22. Khi bấm chọn người, ai quyết định hợp lệ?

**Nói ngắn.** JS đề xuất gameId, phaseId và targetId. C kiểm tra hạn, người thao tác và mục tiêu rồi ghi lựa chọn.

**Đào sâu.** [server/room/room.c:496–530](../server/room/room.c#L496-L530) tách game.action và game.vote. Phiếu công khai phát game.votes. Lựa chọn Sói cập nhật trạng thái cho Sói sống. Kỹ năng riêng khác trả trạng thái riêng. Nút bấm giống nhau về hình thức nhưng danh sách nhận và nội dung phản hồi khác nhau.

### 23. Một phiếu đi muộn sang đêm sau sẽ ra sao?

**Nói ngắn.** Server so mã ván, số pha và thời hạn. Lệnh cũ không được áp dụng sang pha mới.

**Đào sâu.** [server/protocol/command.c:185–186](../server/protocol/command.c#L185-L186) cập nhật thời gian ván trước khi phân lệnh. [server/room/room.c:511–513](../server/room/room.c#L511-L513) từ chối STALE_PHASE khi ván đang chạy và dữ liệu đã cũ. Nếu đã quay hẳn về phòng chờ có thể nhận NO_GAME. Chỉ so tên NIGHT sẽ không phân biệt đêm 1 với đêm 2.

### 24. Web có hỏi server mỗi giây để đồng bộ giờ không?

**Nói ngắn.** Server gửi số mili giây còn lại. Web tự đếm và đợi trạng thái mới khi hết hạn.

**Đào sâu.** [server/game/view.c:152–160](../server/game/view.c#L152-L160) tính remainingMs. [web/js/game.js:285–324](../web/js/game.js#L285-L324) dùng performance.now và bộ hẹn giờ. [server/room/room.c:326–355](../server/room/room.c#L326-L355) tính thời gian chờ poll gần nhất. Nếu máy bị treo tab, khi hiển thị lại [web/js/room.js:402–404](../web/js/room.js#L402-L404) xin state.get. Hai đồng hồ có thể lệch do độ trễ mạng.

### 25. Khi nào gửi một thay đổi nhỏ, khi nào gửi cả trạng thái?

**Nói ngắn.** Khi chỉ phiếu công khai thay đổi, gửi bảng phiếu. Khi vào pha mới hoặc cần đồng bộ lại, gửi trạng thái riêng đầy đủ.

**Đào sâu.** [server/game/view.c:123–130](../server/game/view.c#L123-L130) gửi gameId, phaseId và ballot. [server/game/view.c:148–198](../server/game/view.c#L148-L198) còn chứa players, settings, self, thời gian và các phần tùy pha. [server/room/room.c:577–583](../server/room/room.c#L577-L583) xử lý state.get cho một người. Nhờ đó có thể khôi phục màn hình hiện tại mà không phát lại mọi thao tác trước đó.

### D. Xác thực, sự cố và đo tải

### 26. SQLite và libsodium làm gì trong một lần đăng nhập?

**Nói ngắn.** SQLite lưu và tra bản ghi tài khoản. libsodium xác minh mật khẩu với chuỗi băm đã lưu.

**Đào sâu.** [server/auth/account.c:58–78](../server/auth/account.c#L58-L78) tạo tài khoản, [server/auth/account.c:80–115](../server/auth/account.c#L80-L115) kiểm tra đăng nhập. Việc băm ở máy chủ bảo vệ dữ liệu lưu trữ. Mật khẩu từ trình duyệt vẫn nằm trong lệnh trước khi truyền qua TLS. Khi chiếu DevTools phải dùng thông tin giả và tránh mở frame chứa mật khẩu.

### 27. Worker báo kết quả về poll bằng cách nào?

**Nói ngắn.** Worker xếp kết quả rồi ghi vào eventfd. Luồng mạng theo dõi fd đó bằng poll.

**Đào sâu.** [server/auth/worker.c:22–46](../server/auth/worker.c#L22-L46) và [server/auth/worker.c:62–73](../server/auth/worker.c#L62-L73) dùng hàng đợi phối hợp bằng mutex và biến điều kiện. Theo chiều mạng sang worker có tín hiệu đánh thức khi có việc. Theo chiều về, eventfd báo có kết quả, còn nội dung kết quả nằm trong hàng đợi. [server/net/loop.c:132–149](../server/net/loop.c#L132-L149) lấy kết quả và kiểm tra đúng phiên.

### 28. Client vừa thoát, fd bị cấp cho người khác thì sao?

**Nói ngắn.** Khi xử lý kết quả xác thực muộn, server đối chiếu connection_id và pending_id.

**Đào sâu.** Giả sử B dùng fd 8 và connection_id 11 rồi ngắt. C nhận lại fd 8 nhưng connection_id 12. [server/net/connection.c:20–28](../server/net/connection.c#L20-L28) cấp số kết nối mới, [server/net/loop.c:132–149](../server/net/loop.c#L132-L149) loại kết quả không khớp. Không được đăng nhập C thành tài khoản B chỉ vì trùng fd hoặc chuỗi id do JS đặt.

### 29. Làm sao phát hiện máy tắt Wi-Fi mà không gửi lời chào tạm biệt?

**Nói ngắn.** Có thể nhận EOF hoặc lỗi, còn kết nối im lặng cần cơ chế kiểm tra sống bằng ping, pong và hạn chờ.

**Đào sâu.** [server/net/websocket.c:38–40](../server/net/websocket.c#L38-L40) đặt mốc ban đầu. [server/net/connection.c:30–44](../server/net/connection.c#L30-L44) xử lý khi tới hạn, gửi ping và chờ thêm 10 giây trong nhánh thích hợp. Còn dữ liệu gửi dở có nhánh riêng. Thời gian phát hiện không cố định đúng từ lúc tắt Wi-Fi. Ping kiểm tra đường trao đổi, không xác nhận người chơi đang nhìn màn hình.

### 30. Vì sao kết nối mới vẫn ngồi ghế cũ?

**Nói ngắn.** Ghế trong Game lưu ID tài khoản. Con trỏ socket trong phòng có thể tháo và gắn lại.

**Đào sâu.** [server/room/room.c:218–242](../server/room/room.c#L218-L242) giữ thông tin ván khi rớt mạng. [server/room/room.c:292–324](../server/room/room.c#L292-L324) kiểm tra vé và trạng thái phiên. Khi vé còn hợp lệ, server khôi phục danh tính và phát trạng thái. Vé có hạn 120 giây sau khi server xử lý mất kết nối. Vé trong biến JS không qua được F5. Đăng nhập lại cùng tài khoản là đường khác nếu ván còn đó.

### 31. Hai máy khác mạng truy cập server WSL bằng cách nào?

**Nói ngắn.** Script chạy Cloudflare Tunnel và in URL HTTPS. Trang tự mở WSS theo hostname công khai.

**Đào sâu.** [scripts/online.py:119–140](../scripts/online.py#L119-L140) khởi động đường hầm và server, kiểm tra trước khi hiện liên kết. [web/js/auth.js:161](../web/js/auth.js#L161) chọn ws hoặc wss. Dịch vụ trung gian chuyển tiếp, còn mã C vẫn phân tích HTTP, WebSocket và xử lý phòng. Địa chỉ localhost trên điện thoại chỉ chính điện thoại.

### 32. HTTPS, WSS, Origin và đăng nhập có thay thế nhau được không?

**Nói ngắn.** Mỗi phần xử lý một vấn đề. TLS bảo vệ đường truyền đến điểm kết thúc TLS. Host và Origin giúp kiểm tra yêu cầu trình duyệt. Đăng nhập xác lập tài khoản. Quyền từng lệnh do server xét.

**Đào sâu.** [server/net/http.c:153–225](../server/net/http.c#L153-L225) kiểm tra HTTP và yêu cầu nâng cấp. [server/net/tls.c:16–45](../server/net/tls.c#L16-L45) dùng cho TLS trực tiếp ở C. Khi dùng tunnel, đoạn từ cloudflared đến C là loopback. Một client có thể tự tạo header, vì vậy không lấy Origin làm danh tính người chơi.

### 33. Có thể nói server đã chạy 128 người chơi đồng thời không?

**Nói ngắn.** Số 128 trong phép đo là số kết nối WebSocket echo. Kịch bản đồng bộ trạng thái đo 66 kết nối gồm cả host.

**Đào sâu.** [tests/test_load.py:19–53](../tests/test_load.py#L19-L53) gửi lệnh tới mỗi peer rồi chờ và kiểm tra phản hồi. [tests/test_load.py:70–95](../tests/test_load.py#L70-L95) chuẩn bị các kịch bản. Sáu phòng nhân 11 kết nối là 60 người chơi và 6 quản trò. Đo trên loopback không bao gồm Wi-Fi, 4G hoặc thời gian vẽ DOM.

### 34. P95 2,102 ms có nghĩa gì?

**Nói ngắn.** Trong mẫu đo state.get đã lưu, khoảng 95% độ trễ được ghi nhận không vượt 2,102 mili giây.

**Đào sâu.** [Bảng CSV](ket-qua-tai-10.3.csv) có 231.792 yêu cầu đã kiểm tra trong 10,0019 giây, tương đương khoảng 23.174,7 yêu cầu mỗi giây. P50 là 1,210 ms, P99 là 2,562 ms và lớn nhất là 4,960 ms. P95 không phải trung bình hoặc cam kết cho mọi máy. Đo từ phía client còn tính cả lập lịch và đọc phản hồi.

### 35. Nếu người chơi ở hai phòng cùng thao tác thì có tranh chấp không?

**Nói ngắn.** Các lệnh thay đổi phòng được xử lý lần lượt trong luồng mạng. Mỗi phòng có Game riêng. Worker xác thực chuyển kết quả về thay vì tự sửa ghế.

**Đào sâu.** [server/net/loop.c:218–224](../server/net/loop.c#L218-L224) cho thấy thứ tự một vòng. [server/room/room.c:386–404](../server/room/room.c#L386-L404) tìm ghế trống và gán trước khi trả về. Hai người cùng tranh ghế cuối thì người được xử lý sau thấy phòng đã đầy. Không có bảo đảm ai nhấn chuột trước theo đồng hồ máy cá nhân sẽ được xử lý trước.

### 36. Giới hạn hiện tại của bài tập là gì?

**Nói ngắn.** Số ô kết nối và bộ đệm hữu hạn, phòng và ván nằm trong RAM của một tiến trình. Dừng server mất ván.

**Đào sâu.** [server/net/loop.c:193–204](../server/net/loop.c#L193-L204) quét bảng kết nối. [server/net/websocket.c:47–58](../server/net/websocket.c#L47-L58) đóng kết nối không còn đủ vùng gửi. [server/room/room.c:326–355](../server/room/room.c#L326-L355) quét thời hạn phòng. SQLite có thể giữ tài khoản và avatar qua lần chạy ở chế độ lưu tệp. Kết quả đo hiện tại không chứng minh khả năng chịu tải trên Internet. Đây là những giới hạn có thể chỉ ra trực tiếp trong bài.

## 3. Thực hành trên Windows 11 và WSL 2

### Chuẩn bị trước buổi bảo vệ

Dùng Ubuntu trên WSL 2. Đường dẫn dưới đây ứng với thư mục hiện tại trên ổ D. Nếu đã clone vào Linux thì cd đến nơi có Makefile. Gói netcat-openbsd, curl và iproute2 phục vụ quan sát thủ công.

```bash
cd /mnt/d/2026.1/BTL_TH_LTM
sudo apt update
sudo apt install -y build-essential git python3 libssl-dev openssl libjansson-dev libsqlite3-dev libsodium-dev netcat-openbsd curl iproute2
make -j4
git rev-parse --short HEAD
```

Mỗi demo sau chạy riêng. Ctrl+C ở terminal server để giải phóng cổng trước khi đổi chế độ. Terminal thứ hai dùng để quan sát. Dùng tài khoản mới cho demo trong RAM. Không chiếu mật khẩu, vé hay toàn bộ bản ghi Network lên máy chiếu.

### Bài A – Nhìn thấy kết nối TCP trước khi nói về web

Terminal 1 chạy tại gốc dự án.

```bash
make run-echo PORT=9091
```

Terminal 2 và 3 mỗi nơi mở một kết nối rồi gõ hai câu khác nhau. Nếu terminal tự hiện ký tự lúc gõ, dòng lặp lại sau Enter là phản hồi.

```bash
nc 127.0.0.1 9091
```

Ở terminal khác xem trạng thái.

```bash
ss -ltn 'sport = :9091'
ss -tn 'sport = :9091'
```

Kỳ vọng một listener cùng hai kết nối đã thiết lập khi cả hai nc còn mở. Thoát một nc, đầu kia tiếp tục echo. Mở [server/net/connection.c:91–105](../server/net/connection.c#L91-L105) để chỉ ra nhánh echo ghi vào buffer rồi trả về đúng socket. Echo TCP này không có phòng và không dùng trình duyệt. Đo echo của test-load dùng lệnh JSON WebSocket, xem [server/protocol/command.c:154–156](../server/protocol/command.c#L154-L156).

### Bài B – Demo chính trong khoảng năm phút

```bash
make demo-interactions PORT=9090
```

Chờ 6 client mẫu. Trên Windows mở [trang demo](http://localhost:9090/) trong hai cửa sổ cạnh nhau. F12 → Network → WS, tải lại nếu đã mở trang trước F12. Dùng hai tài khoản khác nhau như Demo_A và Demo_B, mật khẩu thử 8–128 ký tự. Đăng ký rồi đăng nhập. Để tránh lộ thông tin khi chiếu, chỉ mở từng dòng sự kiện cần trình bày.

| Mốc dự kiến | Thao tác | Bằng chứng cần chỉ | Lời giải thích |
|---|---|---|---|
| 0–1 phút | Xem kết nối /ws | Headers có 101, Messages có hello | Một lần nâng cấp cho nhiều lệnh |
| 1–2 phút | A tạo phòng, chờ 6 ghế rồi B vào ghế 07 | room.create, room.join và room.state | Hai client giữ hai socket, cùng trỏ đến một phòng ở C |
| 2–3 phút | B gõ “Chào lớp IT4062” khi còn ở phòng chờ | B có chat.send, ok và chat.message. A nhận chat.message | Đối chiếu [server/room/chat.c:74–82](../server/room/chat.c#L74-L82) và [server/room/room.c:45–53](../server/room/room.c#L45-L53) |
| 3–4 phút | A bật chat người chết, cho bỏ qua, đặt thảo luận 30 giây và phiếu 15 giây, lưu rồi bắt đầu | game.state có phaseId giống nhau nhưng self khác nhau | C chia vai và lọc dữ liệu trước khi gửi |
| 4–5 phút | B không hành động đêm, chờ 5/6 đồng ý rồi bấm bỏ qua | Chuyển VOTE, có game.votes và bảng công khai | Sáu người đồng ý trong bảy người sống đủ 75% làm tròn lên |
| Kết | Sau khi bot loại ghế 07, B gửi tin kênh chết | B có channel DEAD, A không có nội dung này | Bộ lọc ở server chọn người nhận |

Nếu B ngồi sai ghế, đưa B về sảnh khi còn trong phòng chờ, đợi đủ sáu ghế mẫu rồi vào lại. Nếu ván đã chạy, hủy về phòng chờ trước. Không dùng thời gian demo nhanh để suy ra mặc định chế độ thường. Cấu hình từng pha nằm ở [server/game/game.c:12–22](../server/game/game.c#L12-L22).

### Bài C – Chứng minh lỗi một kết nối không làm dừng server

```bash
make demo-reconnect PORT=9090
```

1. Chờ năm client mẫu. Mở trang, bật Preserve log trong Network, đăng ký và đăng nhập. Tạo phòng, ghi mã và bắt đầu sau khi đủ người.
2. Giữ nguyên tab. [Bản mô phỏng](../tests/disconnect.c) bọc send riêng cho chương trình demo. Sau khi đã thấy vé, lần gửi game.state kế tiếp trên fd đã chọn giả lập EPIPE một lần. Terminal báo `DEMO: simulated one disconnected WebSocket (EPIPE)`.
3. Quan sát /ws mới, hello và auth.resume. Đối chiếu cùng mã phòng, cùng quyền host và pha hiện tại. Tránh mở phần data của vé khi trình chiếu.
4. Nếu muốn thử khác biệt, F5 khi ván còn chạy rồi đăng nhập lại. Muốn giả lập EPIPE lần nữa phải chạy lại demo. Đây là lỗi ghi có chủ đích để kiểm tra phục hồi, không mô phỏng mọi kiểu mất mạng.

### Bài D – Kiểm thử và đọc số đo

```bash
make -j4 test-net test-ws
make test-auth test-room
make test-interactions
make test-integration
make -j4 test
make test-load
cat build/load.csv
```

Các dòng đầu dành cho khoanh vùng, `make -j4 test` chạy lại toàn bộ nhóm chức năng. Phép tải chạy riêng. Nếu chỉ cần kết quả tổng thể thì dùng ba dòng cuối. So sánh với [Makefile](../Makefile), [bảng đã lưu](ket-qua-tai-10.3.csv) và [README](../README.md).

| Cần chứng minh | Chạy | Bằng chứng mong đợi |
|---|---|---|
| Đọc ghi từng phần, nhiều socket | `make test-net` | Test kết nối C và TCP hoàn tất |
| Bắt tay, đọc frame, xử lý lỗi | `make test-ws` | Nhóm HTTP và WebSocket hoàn tất |
| Phân quyền theo phiên và phòng | `make test-auth test-room` | Có cả trường hợp đúng và bị từ chối |
| Hành động và kết quả theo pha | `make test-game test-night test-vote` | Kiểm tra cả logic C và giao thức |
| Tích hợp và giao diện | `make test-integration test-ui` | Đọc tên từng kiểm thử và bổ sung quan sát trang thật |
| Chế độ mạng | `make test-lan test-internet` | Đối chiếu thêm hai thiết bị thật theo [LAN](lan.md) và [Internet](internet.md) |

README ghi **90/90 nhóm** ở bản `033d52b`. Các trích dẫn mã của bộ tài liệu này theo `ccaad8f`. Không gọi mốc 90/90 là kết quả chạy mới nếu chưa đo lại. Khi báo cáo kết quả tự chạy, ghi commit, môi trường, lệnh, thời gian, số nhóm đạt và CSV mới. Không cộng số nhóm chạy lẻ lần nữa vào số của make test.

## 4. Khi demo gặp trục trặc

| Dấu hiệu | Kiểm tra theo thứ tự |
|---|---|
| Không mở được trang | Cửa sổ chạy make còn hoạt động, đúng PORT, `ss -ltn`, `curl -i http://localhost:9090/` trong WSL rồi thử lại trình duyệt Windows |
| Trang hiện nhưng chưa kết nối | Mở Network trước khi tải trang, kiểm tra /ws, 101, hello, lỗi JS. Xác nhận không chạy nhầm run-echo |
| Cửa sổ A bị đá khi B đăng nhập | Kiểm tra hai tên khác nhau và mã đóng 4001 tại [web/js/auth.js:171–175](../web/js/auth.js#L171-L175) |
| Có ok nhưng máy kia chưa đổi | Xem event ở máy kia, code phòng, gameId, phaseId và tập người nhận, sau đó mới xem render |
| Đồng hồ hai máy lệch | So remainingMs và lúc nhận, đưa tab về foreground để kiểm tra state.get |
| Không tự nối lại | Kiểm tra có ticket trước lúc rớt, còn tab cũ, còn ván, đã phát hiện socket cũ ngắt và chưa hết hạn |
| Không thấy tài khoản cũ | Phân biệt DB cục bộ, DB Internet và chế độ demo RAM. Kiểm tra đúng chế độ trước khi kết luận lỗi ghi |

## 5. Tự kiểm tra trước khi vào phòng thi

1. **Một câu.** Tự giải thích tại sao C cập nhật được màn hình của B mà không sửa HTML trực tiếp trên máy B.
2. **Một hình.** Vẽ hai socket, vùng đệm và mũi tên từ chat_send qua room_broadcast tới renderChat.
3. **Một phép tính.** Bảy người sống cần 6 đồng ý bỏ qua và ngưỡng treo là 3. Hòa Sói bốc trong nhóm dẫn đầu có phiếu, hòa ban ngày không loại. Chỉ giải thích luật tới mức cần để chỉ ra ai tính kết quả.
4. **Một phản ví dụ.** Nếu gửi mọi vai xuống rồi dùng CSS che, người chơi xem Messages vẫn biết. Chỉ ra private_view và public_players.
5. **Một sự cố.** Nêu cách xử lý send ghi thiếu, EAGAIN, EOF và xác thực trả muộn khi fd đã tái sử dụng.
6. **Một số đo.** Nói rõ loại lệnh, số kết nối, nơi đo, P95 và phần chưa được đo. Luôn phân biệt số liệu lưu sẵn với lần tự chạy.

**Câu chốt.** Mỗi thao tác cần trả lời được ai gửi, byte đi qua socket nào, hàm C nào kiểm tra và đổi dữ liệu, ai được nhận kết quả, hàm JS nào làm màn hình thay đổi. Nếu giải thích được bằng chat rồi áp dụng lại cho bỏ phiếu và mất kết nối, bạn đã nắm được phần mạng cốt lõi.
