# 2. Theo dấu 24 chức năng từ trình duyệt đến C và trở lại

[Học các hàm mạng](01-kien-thuc-lap-trinh-mang.md) · [Ôn bảo vệ](03-on-tap-va-bao-ve.md) · [Giao thức](websocket.md)

**Cách đọc.** Hãy đọc 1–3 rồi nhảy tới 11 nếu muốn hiểu chat ngay. Dùng A làm quản trò, B và C là hai tài khoản khác, D ở sảnh. Mở F12 → Network trước khi tải trang. Chọn WS → ws → Messages để xem từng thông điệp. Quan sát ở cả máy gửi lẫn máy nhận. Chỉ dùng tài khoản thử, tránh chiếu mật khẩu hoặc vé kết nối lại. Mã phòng, ID, nội dung và thứ tự xen kẽ trong các ví dụ đều là minh họa.

1. [Khởi động và chờ nhiều máy](#luong-01)
2. [Tải trang và mã JavaScript](#luong-02)
3. [Mở đường hai chiều để chơi](#luong-03)
4. [Đăng ký tài khoản](#luong-04)
5. [Đăng nhập, xác lập danh tính và đăng xuất](#luong-05)
6. [Đổi avatar và đọc lại sau khi đăng nhập](#luong-06)
7. [Xem sảnh và nhận danh sách mới](#luong-07)
8. [Tạo phòng và xác lập quản trò](#luong-08)
9. [Tham gia, rời phòng và giải tán](#luong-09)
10. [Mời và loại người chơi](#luong-10)
11. [Hai người nhắn tin được với nhau như thế nào?](#luong-11)
12. [Thay luật phòng](#luong-12)
13. [Bắt đầu và chia vai](#luong-13)
14. [Cùng bàn chơi nhưng mỗi người thấy dữ liệu riêng](#luong-14)
15. [Chuyển ngày đêm và đồng hồ](#luong-15)
16. [Chọn mục tiêu ban đêm và nhận kết quả](#luong-16)
17. [Chat riêng giữa các Sói](#luong-17)
18. [Bỏ qua thảo luận](#luong-18)
19. [Bỏ phiếu công khai, đổi phiếu, rút và chốt](#luong-19)
20. [Chat người chết và nhật ký](#luong-20)
21. [Xác định thắng, trả kết quả và quay về phòng](#luong-21)
22. [Mất mạng rồi quay lại đúng ghế](#luong-22)
23. [Nhiều phòng đồng thời](#luong-23)
24. [Chơi qua Internet](#luong-24)

## Bản đồ dùng chung

| Dữ liệu | Ý nghĩa | Câu hỏi giúp tránh nhầm |
|---|---|---|
| `fd` | Số hiệu tài nguyên trong tiến trình C | Đọc/ghi trên socket nào? Số này có thể tái sử dụng. |
| `connection_id` | Một lần kết nối cụ thể | Kết quả worker còn thuộc kết nối đang mở không? |
| `id` ở ngoài `data` | Chuỗi mà JS đặt cho yêu cầu | Phản hồi này trả lời lần bấm nào? |
| `userId`, `senderId`, `targetId` | Danh tính tài khoản theo ngữ cảnh | Ai đang đăng nhập, ai gửi, ai được chọn? |
| `code` | Mã phòng trong sự kiện phòng, mã lỗi trong phản hồi lỗi | Phải đọc cùng `type`. |
| `seat` | Ghế hiển thị từ 1 | Trong mảng C ghế 1 nằm ở chỉ số 0. |
| `gameId`, `phaseId`, `round` | Ván, lần chuyển pha và vòng chơi | Hai đêm có cùng tên nhưng khác lần. |

**Đường đi sau khi đã kết nối.** Hầu hết nút ở phòng gọi cùng một hàm.

[web/js/room.js:63–68](../web/js/room.js#L63-L68)

```javascript
  function send(type, data = {}) {
    if (!user || socket.readyState !== WebSocket.OPEN) return;
    const id = "r" + (++sequence);
    requests.set(id, { type, data });
    socket.send(JSON.stringify({ v: 1, id, type, data }));
  }
```

`++sequence` tăng trước khi ghép chữ r. Map giữ cả kiểu lệnh và dữ liệu. Khi `ok` về, JS tra `id` để biết vừa lưu avatar hay vừa mời bạn, sau đó xóa mục đã xử lý. `socket.send` chỉ giao chuỗi cho trình duyệt. Nếu chưa có người dùng hoặc socket chưa mở, hàm thoát ngay. Xác thực dùng biến `pending` riêng tại [web/js/auth.js:74–84](../web/js/auth.js#L74-L84).

1. [server/net/connection.c:65–108](../server/net/connection.c#L65-L108) đọc byte, [server/net/websocket.c:138–192](../server/net/websocket.c#L138-L192) ráp thông điệp. [server/protocol/command.c:137–192](../server/protocol/command.c#L137-L192) giải mã JSON, kiểm tra phiên bản, cấu trúc, phiên và nhóm lệnh. `!strcmp(a,b)` đúng khi hai chuỗi bằng nhau vì strcmp trả 0.
2. [server/room/room.c:532–600](../server/room/room.c#L532-L600) phân loại tiếp bằng `type`. `json_unpack` vừa đọc trường vừa kiểm tra kiểu. Dấu `!` cuối định dạng đối tượng yêu cầu không thừa khóa. Lỗi có thể dừng tại đây trước khi vào hàm nghiệp vụ.
3. [server/room/room.c:23–53](../server/room/room.c#L23-L53) tạo JSON, [server/net/websocket.c:43–74](../server/net/websocket.c#L43-L74) đóng frame, [server/net/connection.c:109–130](../server/net/connection.c#L109-L130) đẩy byte ra socket. `ok` xác nhận server đã xử lý yêu cầu ở mức ứng dụng. Nó không chứng minh máy khác đã vẽ xong.
4. [web/js/auth.js:103–121](../web/js/auth.js#L103-L121) đọc event, [web/js/room.js:348–397](../web/js/room.js#L348-L397) tách phản hồi có ID và sự kiện chủ động. Hãy tìm cả hai khi kiểm tra. Không giả định mỗi lệnh chỉ tạo một tin.

[web/js/room.js:381–395](../web/js/room.js#L381-L395)

```javascript
    if (type === "game.votes") gameUI.receiveVotes(data);
    if (type === "game.skips") interactions.receiveSkip(data);
    if (type === "room.state" || type === "game.state" || type === "game.result") renderRoom(data);
    if (type === "lobby.state" && !room) renderLobby(data.rooms);
    if (type === "room.invited" && !room) {
      invites.set(data.code, data.hostName);
      renderInvites();
    }
    if (room && data.code === room.code) {
      if (type === "chat.message") renderChat(data);
      if (type === "room.removed" || type === "room.closed") {
        user.inGame = false;
        exitRoom();
        notice(type === "room.removed" ? "Quản trò đã loại bạn khỏi phòng." : "Phòng đã đóng.", true);
      }
```

<a id="luong-01"></a>

## 01. Khởi động và chờ nhiều máy

**Từ terminal.** `make run PORT=8080` gọi chương trình đã biên dịch. [server/main.c:47–105](../server/main.c#L47-L105) xử lý tham số. [server/net/loop.c:152–190](../server/net/loop.c#L152-L190) chuẩn bị tài nguyên theo chế độ. Ở chế độ web cần có tệp tĩnh, phần xác thực và cổng nghe. Khi chưa mở trình duyệt vẫn có socket đang nghe.

[server/net/loop.c:193–208](../server/net/loop.c#L193-L208)

```c
    while (!*stop_requested) {
        int timeout = room_tick(connection_time_ms(), POLL_TIMEOUT_MS);
        // Một lệnh có thể xếp dữ liệu cho nhiều socket, kể cả client đang im lặng.
        room_refresh_lobby();
        for (int i = 1; i <= MAX_CLIENTS; i++) {
            if (sockets[i].fd >= 0) {
                sockets[i].events = connection_events(&clients[i]);
                if (connection_pending(&clients[i]))
                    timeout = 0;
            }
        }
        int ready = poll(sockets, AUTH_FD + 1, timeout);
        if (ready < 0) {
            if (errno == EINTR)
                continue;
            perror("poll");
```

`poll` đợi sự kiện hoặc hết hạn. [server/net/loop.c:60–92](../server/net/loop.c#L60-L92) nhận từng kết nối bằng accept4, gán vào ô trống, tạo trạng thái riêng. [server/net/loop.c:209–227](../server/net/loop.c#L209-L227) xử lý nhiều nguồn công việc. Socket nghe tiếp tục nhận khách. Mỗi tab có thể tạo nhiều kết nối ngắn để tải tệp và một kết nối dài để chơi.

**Thử.** Dùng `ss -ltn 'sport = :8080'` trước khi mở trang và `ss -tn 'sport = :8080'` sau khi mở hai tab. Chờ tải xong. LISTEN là chờ kết nối, ESTAB là đã thiết lập TCP. Số dòng ESTAB không cho biết số tài khoản đã đăng nhập.

<a id="luong-02"></a>

## 02. Tải trang và mã JavaScript

`GET / HTTP/1.1` đi tới socket vừa nhận. [server/net/http.c:34–76](../server/net/http.c#L34-L76) chuẩn bị nội dung tĩnh. [server/net/connection.c:65–82](../server/net/connection.c#L65-L82) chọn bộ phân tích theo trạng thái kết nối. [server/net/http.c:169–225](../server/net/http.c#L169-L225) xác định yêu cầu lấy tài nguyên hay nâng cấp. HTML cho trình duyệt biết còn cần những tệp nào. Từng yêu cầu CSS/JS có phản hồi riêng.

[server/net/http.c:227–246](../server/net/http.c#L227-L246)

```c
size_t http_request(Connection *c, const unsigned char *data, size_t size)
{
    const unsigned char *end = memmem(data, size, "\r\n\r\n", 4);
    if (!end && size < MAX_HEADER)
        return 0;
    if (!end || (size_t)(end - data) + 4 > MAX_HEADER) {
        respond(c, "431 Request Header Fields Too Large", NULL);
        return size;
    }
    size_t length = (size_t)(end - data) + 4;
    char header[MAX_HEADER];
    for (size_t i = 0; i < length; i++) {
        unsigned char ch = data[i];
        if ((ch == '\r' && (i + 1 >= length || data[i + 1] != '\n')) ||
            (ch == '\n' && (!i || data[i - 1] != '\r')) || ch == 127 ||
            (ch < 32 && ch != '\r' && ch != '\n' && ch != '\t')) {
            respond(c, "400 Bad Request", NULL);
            return length;
        }
    }
```

TCP có thể mới giao nửa dòng tiêu đề. Tìm dấu kết thúc phần header tránh xử lý khi đường dẫn hoặc Host chưa đến đủ. Phản hồi tệp có độ dài và kiểu nội dung để trình duyệt hiểu byte. Với phản hồi có `Connection: close`, C gửi nốt rồi đóng. Trang đã tải vẫn nằm trong trình duyệt.

**Thử.** `curl -i http://127.0.0.1:8080/ | head -n 12` và tab Network → Doc, JS. Phân biệt lỗi tệp tĩnh với tình huống trang hiện đẹp nhưng nút đăng nhập chưa sẵn sàng. Trường hợp sau hãy xem bước 03.

<a id="luong-03"></a>

## 03. Mở đường hai chiều để chơi

[web/js/auth.js:155–163](../web/js/auth.js#L155-L163)

```javascript
function connect() {
  clearTimeout(retryTimer);
  find("#retry").hidden = true;
  find("#status").textContent = "Đang kết nối";
  find("#status").className = "";
  notify("");
  socket = new WebSocket((location.protocol === "https:" ? "wss://" : "ws://") + location.host + "/ws");
  socket.onmessage = onMessage;
  socket.onclose = event => {
```

`location.host` giữ cả cổng nếu URL có cổng. Trình duyệt tự thêm các header bắt tay. [server/net/http.c:169–225](../server/net/http.c#L169-L225) kiểm tra yêu cầu, [server/net/websocket.c:9–41](../server/net/websocket.c#L9-L41) tính WebSocket Accept. C gửi liền hai phần.

[server/net/websocket.c:27–40](../server/net/websocket.c#L27-L40)

```c
    // HTTP 101 và frame hello được gửi liên tiếp trong cùng hàng đợi.
    const char hello[] = "{\"v\":1,\"type\":\"hello\",\"data\":{\"maxMessageBytes\":16384}}";
    size_t n = (size_t)snprintf((char *)c->buffer, sizeof(c->buffer),
                                "HTTP/1.1 101 Switching Protocols\r\n"
                                "Upgrade: websocket\r\nConnection: Upgrade\r\n"
                                "Sec-WebSocket-Accept: %s\r\n\r\n", accept);
    c->buffer[n++] = 0x81;
    c->buffer[n++] = sizeof(hello) - 1;
    memcpy(c->buffer + n, hello, sizeof(hello) - 1);
    c->length = n + sizeof(hello) - 1;
    c->sent = 0;
    c->state = WEBSOCKET;
    c->deadline = connection_time_ms() + 30000;
    return true;
```

`0x81` đánh dấu frame văn bản hoàn chỉnh. Hai byte đầu này thuộc WebSocket, đứng sau dòng trống kết thúc HTTP. [web/js/auth.js:103–117](../web/js/auth.js#L103-L117) chỉ bật trạng thái kết nối sau `hello`. Như vậy có ba mốc khác nhau gồm TCP thành công, HTTP 101 và ứng dụng đã sẵn sàng.

```mermaid
sequenceDiagram
    participant B as Trình duyệt
    participant S as C Server
    B->>S: GET / và các tệp
    S-->>B: HTTP 200 cùng nội dung
    B->>S: GET /ws với Upgrade trên kết nối mới
    S-->>B: HTTP 101
    S-->>B: hello
    B->>S: Lệnh JSON trên kết nối đã nâng cấp
```

**Thử.** So sánh Headers và Messages của /ws. Khi gửi ba tin chat, không xuất hiện thêm ba lần 101. Nếu chỉ thấy 200 của trang chủ, kiểm tra JS có chạy và /ws có bị chặn không.

<a id="luong-04"></a>

## 04. Đăng ký tài khoản

[web/js/auth.js:193–205](../web/js/auth.js#L193-L205)

```javascript
form.onsubmit = event => {
  event.preventDefault();
  if (!/^[A-Za-z0-9_]{3,24}$/.test(username.value))
    return notify(messages.INVALID_USERNAME);
  const count = Array.from(password.value).length;
  if (count < 8 || count > 128)
    return notify(messages.INVALID_PASSWORD);
  if (registering && password.value !== confirmation.value)
    return notify("Mật khẩu xác nhận chưa khớp.");
  request(registering ? "auth.register" : "auth.login", {
    username: username.value, password: password.value
  });
};
```

Sự kiện submit bị chặn để trang không tải lại. JS kiểm tra tên, chiều dài và xác nhận mật khẩu. Chỉ hai trường đi lên. Ví dụ dùng mật khẩu giả trong dữ liệu thử.

```json
{"v":1,"id":"1","type":"auth.register","data":{"username":"Binh_01","password":"matkhau_demo"}}
```

[server/protocol/command.c:91–115](../server/protocol/command.c#L91-L115) kiểm tra lại ở C, chọn REGISTER và gửi bản sao yêu cầu cho worker. [server/auth/worker.c:62–73](../server/auth/worker.c#L62-L73) thêm việc vào hàng đợi. Trong [server/auth/account.c:58–78](../server/auth/account.c#L58-L78), chuỗi băm được lưu bằng câu INSERT. Trường hợp trùng tên được chuyển thành `USERNAME_TAKEN` ở [server/protocol/command.c:195–216](../server/protocol/command.c#L195-L216). Tạo tài khoản thành công vẫn cần đăng nhập vì đoạn gắn user_id chỉ chạy cho LOGIN.

[server/auth/worker.c:22–46](../server/auth/worker.c#L22-L46)

```c
static void *run(void *unused)
{
    (void)unused;
    for (;;) {
        pthread_mutex_lock(&lock);
        while (!stopping && completed == submitted)
            pthread_cond_wait(&available, &lock);
        if (stopping) {
            pthread_mutex_unlock(&lock);
            break;
        }
        unsigned slot = completed % CAPACITY;
        pthread_mutex_unlock(&lock);

        // Không giữ khóa trong lúc băm hoặc truy vấn SQLite.
        account_execute(&requests[slot], &results[slot]);
        sodium_memzero(&requests[slot], sizeof(requests[slot]));

        pthread_mutex_lock(&lock);
        completed++;
        pthread_mutex_unlock(&lock);
        while (eventfd_write(notify_fd, 1) < 0 && errno == EINTR) {}
    }
    return NULL;
}
```

**Cách lần theo hai luồng.** Tìm điểm worker nhả khóa trước khi tính toán và điểm báo eventfd sau khi xếp kết quả. Luồng mạng vẫn có thể phục vụ chat của người khác trong lúc băm.

**Thử.** Đăng ký cùng tên ở hai cửa sổ với dữ liệu thử. Xem `id` trên từng kết nối. Hai cửa sổ được phép dùng cùng chuỗi id, còn tên tài khoản phải duy nhất.

<a id="luong-05"></a>

## 05. Đăng nhập, xác lập danh tính và đăng xuất

Đổi `type` ở ví dụ trên thành `auth.login` và dùng id mới. [server/auth/account.c:80–115](../server/auth/account.c#L80-L115) truy vấn tên, kiểm tra chuỗi hash bằng libsodium, dùng phép kiểm tra giả khi không có người dùng. [server/net/loop.c:132–149](../server/net/loop.c#L132-L149) đối chiếu kết quả với kết nối và yêu cầu đang đợi.

[server/protocol/command.c:195–216](../server/protocol/command.c#L195-L216)

```c
void command_auth_result(Connection *c, const AuthResult *result)
{
    c->pending_id[0] = '\0';
    const char *error = NULL;
    switch (result->status) {
    case AUTH_OK:
        c->avatar = result->avatar;
        if (result->action == LOGIN) {
            c->user_id = result->user_id;
            strcpy(c->username, result->username);
            room_online(c);
            room_resume(c);
        }
        break;
    case NAME_TAKEN: error = "USERNAME_TAKEN"; break;
    case INVALID_CREDENTIALS: error = "INVALID_CREDENTIALS"; break;
    case STORAGE_ERROR: error = "STORAGE_ERROR"; break;
    }
    reply(c, result->id, error);
    if (c->room && c->room->game.phase != LOBBY)
        game_publish(c->room, connection_time_ms());
}
```

Từ đây `c->user_id` là nguồn danh tính cho hành động. `room_online` đưa phiên vào danh sách, `room_resume` tìm ghế cũ nếu còn ván. [server/protocol/command.c:12–35](../server/protocol/command.c#L12-L35) dựng phản hồi. [web/js/auth.js:118–154](../web/js/auth.js#L118-L154) chuyển sang màn hình tương ứng. Nếu có phiên cũ của cùng tài khoản, xem [server/net/loop.c:116–129](../server/net/loop.c#L116-L129) để thấy cách máy chủ xử lý phiên trước.

```mermaid
sequenceDiagram
    participant B as Web
    participant N as Luồng mạng
    participant W as Worker
    participant D as SQLite
    B->>N: auth.login
    N->>W: Xếp yêu cầu và báo điều kiện
    W->>D: Tra tài khoản
    D-->>W: Bản ghi nếu có
    Note over W: Xác minh mật khẩu
    W-->>N: Xếp kết quả và báo eventfd
    N-->>B: ok hoặc error cùng id
```

**Thử.** Đăng nhập sai, rồi đúng. Khi đăng xuất, [server/protocol/command.c:163–172](../server/protocol/command.c#L163-L172) thu hồi vé, xử lý rời phiên và xóa danh tính. `auth.me` kiểm tra tài khoản trên kết nối hiện tại. Một kết nối WebSocket còn mở vẫn có thể ở trạng thái chưa đăng nhập.

<a id="luong-06"></a>

## 06. Đổi avatar và đọc lại sau khi đăng nhập

[web/js/room.js:106–130](../web/js/room.js#L106-L130) chọn mẫu, gửi `profile.avatar` với `{"avatar":2}`. Đây là số chỉ mẫu, nên không cần gửi ảnh nhị phân cho từng người.

[server/protocol/command.c:117–135](../server/protocol/command.c#L117-L135)

```c
static void set_avatar(Connection *c, const char *id, json_t *data)
{
    json_int_t value;
    if (!c->user_id)
        reply(c, id, "NOT_AUTHENTICATED");
    else if (c->room)
        reply(c, id, "ALREADY_IN_ROOM");
    else if (json_unpack(data, "{s:I!}", "avatar", &value) || value < 1 || value > AVATAR_COUNT)
        reply(c, id, "INVALID_COMMAND");
    else {
        AuthRequest request = {.action = SET_AVATAR, .connection_id = c->connection_id,
                               .user_id = c->user_id, .avatar = (int)value};
        strcpy(request.id, id);
        if (worker_submit(&request))
            strcpy(c->pending_id, id);
        else
            reply(c, id, "SERVER_BUSY");
    }
}
```

C kiểm tra người dùng, phòng và khoảng giá trị, lấy ID từ phiên rồi chuyển cho worker. [server/auth/account.c:117–139](../server/auth/account.c#L117-L139) ghi lựa chọn theo tài khoản. Khi thành công, [web/js/room.js:358–366](../web/js/room.js#L358-L366) lấy avatar từ phản hồi, cập nhật mô hình người dùng và thay phần tử DOM. Khi vào phòng, dữ liệu người chơi đi theo trạng thái phòng để các máy vẽ cùng lựa chọn.

**Thử.** Ở sảnh đổi mẫu, đăng xuất, đăng nhập lại. Với `make run` có thể dừng và chạy lại cùng DB. Đối chiếu `make online-demo` sau khi dừng tiến trình, DB trong RAM bị mất. Hai chế độ dùng hai nguồn lưu khác nhau.

<a id="luong-07"></a>

## 07. Xem sảnh và nhận danh sách mới

Khi rời phòng hoặc vừa đăng nhập ở ngoài ván, [web/js/room.js:70–92](../web/js/room.js#L70-L92) dọn giao diện cũ và gọi `room.list` với `data` rỗng. [server/room/room.c:536–542](../server/room/room.c#L536-L542) đặt `watching_lobby`, trả `ok` chứa `rooms`. [server/room/room.c:155–170](../server/room/room.c#L155-L170) chỉ lấy phòng chờ có host, đếm các con trỏ ghế khác NULL. Host có trường riêng nên không cộng vào count.

[server/room/room.c:172–184](../server/room/room.c#L172-L184)

```c
void room_refresh_lobby(void)
{
    if (!lobby_changed)
        return;
    lobby_changed = false;
    json_t *data = list_rooms();
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Connection *c = online[i];
        if (active(c) && c->watching_lobby && !c->room)
            send_message(c, NULL, "lobby.state", json_incref(data));
    }
    json_decref(data);
}
```

Khi phòng đổi, cờ chung báo cần tính lại. Một lần quét tạo danh sách dùng chung, rồi mỗi kết nối phù hợp nhận `lobby.state`. Hai nhánh khác nhau ở [web/js/room.js:373–385](../web/js/room.js#L373-L385) đều gọi `renderLobby` tại [web/js/room.js:156–181](../web/js/room.js#L156-L181). Nhiều thay đổi trước lần quét có thể gộp vào một trạng thái mới nhất.

**Thử.** D đứng yên ở sảnh. A tạo phòng, B vào. D thấy số ghế đổi dù D không gửi lại room.list. D không nhận chat trong phòng. Khi bắt đầu ván, phòng không còn thuộc danh sách có thể vào.

<a id="luong-08"></a>

## 08. Tạo phòng và xác lập quản trò

[web/js/room.js:399](../web/js/room.js#L399) gửi `room.create`. [server/room/room.c:543–544](../server/room/room.c#L543-L544) chặn người đã ở phòng. [server/room/room.c:195–203](../server/room/room.c#L195-L203) tạo mã, thử lại nếu đã tồn tại.

[server/room/room.c:368–384](../server/room/room.c#L368-L384)

```c
static const char *create(Connection *c, const char *id)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        if (r->code[0])
            continue;
        generate_code(r->code);
        r->settings = game_defaults(fast_mode());
        r->host = c;
        c->room = r;
        c->watching_lobby = false;
        room_ok(c, id, json_pack("{s:s}", "code", r->code));
        publish_state(r);
        return NULL;
    }
    return "SERVER_BUSY";
}
```

`r->host = c` cho phòng biết gửi tin quản trò qua kết nối nào. `c->room = r` giúp yêu cầu sau tìm đúng phòng. Hai con trỏ cùng chỉ tới các đối tượng đang sống trong tiến trình. Không gửi địa chỉ bộ nhớ qua mạng. `room_ok` trả mã cho người tạo. `publish_state` tại [server/room/room.c:71–93](../server/room/room.c#L71-L93) gửi danh sách ghế, thông tin host và cài đặt, rồi báo sảnh cần làm mới.

**Thử.** A tạo phòng, so sánh ba thông điệp ở hai máy. A có ok và room.state, D ở sảnh có lobby.state. Phòng mới có host dù mảng players rỗng nếu không dùng bot.

<a id="luong-09"></a>

## 09. Tham gia, rời phòng và giải tán

[web/js/room.js:405–408](../web/js/room.js#L405-L408) bỏ khoảng trắng, đổi chữ hoa. `room.join` mang `{"code":"AB23"}` với mã phải thay bằng giá trị trên màn hình. [server/room/room.c:545–546](../server/room/room.c#L545-L546) kiểm tra cấu trúc và tư cách hiện tại.

[server/room/room.c:386–404](../server/room/room.c#L386-L404)

```c
static const char *join(Connection *c, const char *id, const char *code)
{
    Room *r = find_room(code);
    if (r && r->game.phase != LOBBY)
        return "GAME_IN_PROGRESS";
    if (!r || !active(r->host))
        return "ROOM_NOT_FOUND";
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (r->players[i])
            continue;
        r->players[i] = c;
        c->room = r;
        c->watching_lobby = false;
        room_ok(c, id, json_pack("{s:i}", "seat", i + 1));
        publish_state(r);
        return NULL;
    }
    return "ROOM_FULL";
}
```

C kiểm tra pha, sự tồn tại và host trước khi tìm ghế. `continue` bỏ ghế đã có người. Dòng gán rồi return đảm bảo một lần xử lý chỉ lấy một ghế. Hai người cùng bấm lúc còn một ghế sẽ được luồng mạng xử lý tuần tự. Lần sau thấy mảng đã cập nhật. `seat` trả riêng giúp xác định ghế, `room.state` cho cả phòng cập nhật lưới ở [web/js/room.js:251–345](../web/js/room.js#L251-L345).

**Thử.** B rời bằng `room.leave`, xem [server/room/room.c:584–590](../server/room/room.c#L584-L590) và [server/room/room.c:205–255](../server/room/room.c#L205-L255). B về sảnh, phòng thấy ghế trống. A rời phòng chờ thì các thành viên nhận `room.closed`. Phân biệt với mất mạng trong ván ở mục 22.

<a id="luong-10"></a>

## 10. Mời và loại người chơi

[server/room/room.c:591–599](../server/room/room.c#L591-L599)

```c
    if (c->room->host != c)
        return "FORBIDDEN";
    if (!strcmp(type, "room.settings"))
        return update_settings(r, id, data);
    if (!strcmp(type, "room.invite") && !json_unpack(data, "{s:s!}", "username", &value))
        return invite(c->room, id, value);
    if (!strcmp(type, "room.kick") && !json_unpack(data, "{s:I!}", "targetId", &target_id))
        return kick(c->room, id, target_id);
    return "INVALID_COMMAND";
```

Nhánh trên chạy sau kiểm tra phòng và LOBBY. `c->room->host != c` so sánh kết nối đã được gắn vào phòng. Sửa HTML để thấy nút không thay đổi được con trỏ này.

| Bước | Mời B | Loại B |
|---|---|---|
| A gửi | `room.invite` với `{"username":"Binh_01"}` | `room.kick` với `{"targetId":42}` |
| C tìm ai | [server/room/room.c:406–425](../server/room/room.c#L406-L425) so tên trong online, kiểm tra người nhận và chỗ trống | [server/room/room.c:427–439](../server/room/room.c#L427-L439) so ID với từng ghế trong chính phòng |
| B nhận | `room.invited` kèm mã và tên host | `room.removed` kèm mã rồi C xử lý leave |
| Web | [web/js/room.js:140–155](../web/js/room.js#L140-L155) và [web/js/room.js:385–388](../web/js/room.js#L385-L388) lưu lời mời, chấp nhận sẽ join | [web/js/room.js:389–395](../web/js/room.js#L389-L395) kiểm tra mã, dọn phòng và thông báo |

**Thử.** A mời B, để B chưa bấm nhận, xem số ghế vẫn như cũ. Lời mời không giữ ghế. Sau khi B nhận, A loại B. B vẫn có phiên đăng nhập nên có thể tham gia lại nếu còn chỗ. Đây không phải danh sách cấm.

<a id="luong-11"></a>

## 11. Hai người nhắn tin được với nhau như thế nào?

**Bước 1 – thu nội dung.** Ở phòng chờ, B gõ “Chào C” rồi Enter.

[web/js/room.js:427–436](../web/js/room.js#L427-L436)

```javascript
  $("#chat").onsubmit = event => {
    event.preventDefault();
    if ($("#text").disabled) return;
    const text = $("#text").value.trim();
    if (!text || Array.from(text).length > 300) return notice(errors.INVALID_MESSAGE, true);
    const data = room.gameId ? { text, gameId: room.gameId, phaseId: room.phaseId } : { text };
    send(interactions.inDeadChat() ? "chat.dead" : "chat.send", data);
    $("#text").value = "";
    $("#text").focus();
  };
```

`preventDefault` giữ nguyên trang và socket. JS kiểm tra ô nhập, trim hai đầu, kiểm tra số điểm mã Unicode. Trong phòng chờ chỉ gửi text. Trong ván, JS thêm hai thông tin kiểm tra độ mới. Bấm gửi xong ô nhập được xóa ngay. Tin trong khung hội thoại còn phải chờ server.

```json
{"v":1,"id":"r8","type":"chat.send","data":{"text":"Chào C"}}
```

**Bước 2 – từ chuỗi tới hàm C.** [web/js/room.js:63–68](../web/js/room.js#L63-L68) stringify đối tượng. Trình duyệt đóng frame có mask. `recv` có thể trả một phần. [server/net/websocket.c:138–192](../server/net/websocket.c#L138-L192) xử lý frame rồi [server/protocol/command.c:137–192](../server/protocol/command.c#L137-L192) đọc lệnh. [server/room/room.c:547–559](../server/room/room.c#L547-L559) yêu cầu đã có phòng và truyền cờ dead vào chat_send. Không có bước máy B kết nối tới địa chỉ máy C.

**Bước 3 – xét quyền.** [server/room/chat.c:32–61](../server/room/chat.c#L32-L61) xác định pha và tư cách. [server/room/chat.c:63–72](../server/room/chat.c#L63-L72) kiểm tra hạn và giới hạn 8 tin trong một cửa sổ 5 giây của kết nối. Khi bị từ chối, lệnh trả mã lỗi, không chạy đoạn phát dưới đây.

[server/room/chat.c:74–82](../server/room/chat.c#L74-L82)

```c
    // Chỉ lấy danh tính và phòng từ phiên đã được xác thực.
    room_ok(c, id, json_object());
    json_t *message = json_pack("{s:s,s:I,s:s,s:s}", "code", c->room->code,
                                "senderId", (json_int_t)c->user_id, "username", c->username, "text", text);
    if (wolves || dead)
        send_private(c->room, message, dead);
    else
        room_broadcast(c->room, "chat.message", message);
    return NULL;
```

`c` chính là kết nối đã nhận byte. `senderId` và `username` lấy từ phiên của B. Nếu client được tùy ý điền các trường này thì có thể mạo danh. Kiểu `I` trong json_pack đi cùng json_int_t. `message` chứa dữ liệu ứng dụng, chưa có khung WebSocket.

**Bước 4 – chia cho từng người.**

[server/room/room.c:35–53](../server/room/room.c#L35-L53)

```c
void room_ok(Connection *c, const char *id, json_t *data)
{
    send_message(c, id, "ok", data);
}

void room_event(Connection *c, const char *type, json_t *data)
{
    send_message(c, NULL, type, data);
}

void room_broadcast(const Room *room, const char *type, json_t *data)
{
    send_message(room->host, NULL, type, json_incref(data));
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (room->players[i])
            send_message(room->players[i], NULL, type, json_incref(data));
    }
    json_decref(data);
}
```

`room_ok` có id. `room_broadcast` gửi host rồi duyệt ghế, bao gồm chính B. `json_incref` tăng số tham chiếu tới cùng dữ liệu vì mỗi lần đóng gói sẽ nhận quyền sở hữu một tham chiếu. `json_decref` cuối cùng nhả tham chiếu ban đầu. Từng kết nối có vùng gửi riêng.

[server/room/room.c:23–33](../server/room/room.c#L23-L33)

```c
static void send_message(Connection *c, const char *id, const char *type, json_t *data)
{
    json_t *message = json_pack("{s:i,s:s,s:o}", "v", 1, "type", type, "data", data);
    if (id)
        json_object_set_new(message, "id", json_string(id));
    char payload[MAX_MESSAGE];
    size_t n = json_dumpb(message, payload, sizeof(payload), JSON_COMPACT);
    if (active(c) && n && n <= sizeof(payload))
        ws_frame(c, WS_TEXT, payload, n);
    json_decref(message);
}
```

`json_dumpb` tạo n byte. Kiểm tra kích thước trước khi gọi ws_frame. [server/net/websocket.c:43–74](../server/net/websocket.c#L43-L74) xếp khung. [server/net/connection.c:109–130](../server/net/connection.c#L109-L130) mới ghi xuống socket và giữ vị trí nếu gửi dở. Broadcast ở đây là vòng lặp trên các kết nối TCP độc lập.

```mermaid
sequenceDiagram
    participant B as B gửi
    participant S as C Server
    participant A as A quản trò
    participant C as C cùng phòng
    participant D as D ở sảnh
    B->>S: chat.send r8
    S-->>B: ok r8
    S-->>A: chat.message
    S-->>B: chat.message
    S-->>C: chat.message
    Note over D: Không thuộc tập người nhận
```

Sơ đồ mô tả quan hệ gửi nhận. Thời điểm A vẽ xong có thể trước hoặc sau B. TCP chỉ giữ thứ tự trên từng kết nối. Đây là hai thông điệp riêng mà B có thể thấy lần lượt.

```json
{"v":1,"type":"ok","id":"r8","data":{}}
```

```json
{"v":1,"type":"chat.message","data":{"code":"AB23","senderId":42,"username":"Binh_01","text":"Chào C"}}
```

**Bước 5 – máy C vẽ tin.** [web/js/auth.js:103–121](../web/js/auth.js#L103-L121) gọi JSON.parse, chuyển tiếp sang roomUI. [web/js/room.js:389–390](../web/js/room.js#L389-L390) kiểm tra mã phòng.

[web/js/room.js:194–208](../web/js/room.js#L194-L208)

```javascript
  function renderChat(data) {
    const mine = data.senderId === user.userId;
    const row = element("div", undefined, mine ? "bubble mine" : "bubble");
    if (data.channel === "WOLVES") row.classList.add("wolf-message");
    if (data.channel === "DEAD") row.classList.add("dead-message");
    const sender = data.username + (data.channel === "WOLVES" ? " · Sói" :
      data.channel === "DEAD" ? " · Người chết" :
      data.senderId === room.hostId ? " · Quản trò" : "");
    const author = room.players.find(p => p.id === data.senderId);
    const line = element("div", undefined, "speech");
    line.append(element("small", sender), element("div", data.text));
    row.append(avatar(data.senderId, author ? author.avatar : room.hostAvatar), line);
    $("#messages").append(row);
    scrollChat();
  }
```

C so ID người gửi với tài khoản đang xem để chọn lớp CSS. Cùng dữ liệu nhưng B thấy bong bóng của mình, C thấy tin của bạn. `append` thêm hàng vào DOM. Nếu JS tự thêm ngay lúc bấm rồi lại thêm khi nhận sự kiện, B sẽ thấy hai bản.

**Thử và chẩn đoán.** Mở Messages hai cửa sổ. Nếu B không có lệnh đi, xem ô nhập và readyState. Có error thì xem data.code. B có ok nhưng C không có event thì kiểm tra cùng phòng, pha và kênh. C có event nhưng màn hình trống thì đặt breakpoint tại renderChat. Kiểm tra riêng máy D để chứng minh phạm vi gửi.

<a id="luong-12"></a>

## 12. Thay luật phòng

[web/js/room.js:215–249](../web/js/room.js#L215-L249) điền biểu mẫu. Gửi kiểu boolean và số, tránh chuỗi `"30"`. Ví dụ một yêu cầu hợp lệ ở phòng chờ của host.

```json
{"v":1,"id":"r9","type":"room.settings","data":{"revealOnDeath":false,"deadChat":true,"allowSkip":true,"night":30,"witch":12,"discuss":60,"vote":30}}
```

[server/room/room.c:95–109](../server/room/room.c#L95-L109)

```c
static const char *update_settings(Room *room, const char *id, json_t *data)
{
    int reveal, dead_chat = room->settings.dead_chat, allow_skip = room->settings.allow_skip;
    json_int_t night, witch, discuss, vote;
    if (json_unpack(data, "{s:b,s?:b,s?:b,s:I,s:I,s:I,s:I!}", "revealOnDeath", &reveal,
                    "deadChat", &dead_chat, "allowSkip", &allow_skip,
                    "night", &night, "witch", &witch, "discuss", &discuss, "vote", &vote))
        return "INVALID_COMMAND";
    bool fast = fast_mode();
    if (!(night == 15 || night == 30 || night == 45 || night == 60 || (fast && night == 5)) ||
        !(witch == 10 || witch == 12 || witch == 15 || witch == 20 || (fast && witch == 2)) ||
        !(discuss == 30 || discuss == 60 || discuss == 90 || discuss == 120 || (fast && discuss == 6)) ||
        !(vote == 15 || vote == 30 || vote == 45 || vote == 60 || (fast && vote == 3)))
        return "INVALID_SETTINGS";

```

`s?:b` cho phép vắng trường và giữ giá trị đọc trước từ phòng. C kiểm tra tất cả trước khi ghi ở [server/room/room.c:110–120](../server/room/room.c#L110-L120). Một trường sai làm cả yêu cầu bị từ chối. Host nhận ok để đóng hộp thoại, mọi máy nhận room.state để vẽ cùng luật. [server/room/room.c:584–594](../server/room/room.c#L584-L594) khóa thay đổi khi đã vào ván.

**Thử.** Tắt lộ vai, thay thời lượng thảo luận. So sánh settings của A và B. Đến khi có người chết kiểm tra JSON của người khác ở mục 14. Tránh nhầm việc người chơi vẫn thấy vai của chính họ với lộ vai công khai.

<a id="luong-13"></a>

## 13. Bắt đầu và chia vai

[web/js/room.js:400](../web/js/room.js#L400) gửi `game.start` với đối tượng rỗng. [server/room/room.c:560–566](../server/room/room.c#L560-L566) xác minh quyền. [server/room/room.c:441–464](../server/room/room.c#L441-L464) chép thông tin từ ghế vào mô hình ván, kiểm tra điều kiện khởi động và phát kết quả ban đầu. Quản trò ở ngoài 5–10 ghế chơi.

[server/game/game.c:94–111](../server/game/game.c#L94-L111)

```c
    // Các phần tử còn lại có giá trị 0, tức Dân Làng.
    Role deck[ROOM_SEATS] = {WEREWOLF, SEER, WITCH, GUARD};
    if (count >= 7)
        deck[4] = WEREWOLF;
    for (int i = count - 1; i > 0; i--) {
        int j = (int)randombytes_uniform((uint32_t)i + 1);
        Role temp = deck[i];
        deck[i] = deck[j];
        deck[j] = temp;
    }

    // Trộn vai, giữ nguyên số ghế kể cả khi có ghế trống ở giữa.
    int next = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (game->players[i].id)
            game->players[i].role = deck[next++];
    }
    snprintf(game->id, sizeof(game->id), "g%08x%08x", randombytes_random(), randombytes_random());
```

Các mục còn lại của mảng khởi tạo bằng 0. Với 7 người, bộ vai có hai Sói. Vòng lặp đi từ cuối về đầu, mỗi bước chọn j trong đoạn 0 đến i rồi đổi chỗ. Vòng sau bỏ qua ghế trống. Vì thế hai người không phải đổi vị trí trên lưới khi vai thay đổi. gameId mới tách lệnh hai ván liên tiếp trong một phòng.

**Thử.** Bắt đầu khi chưa đủ người rồi khi đủ. Theo dõi game.state đầu ở hai ghế. Chia vai diễn ra trong C trước khi phát trạng thái NIGHT. Không cần lệnh từ client xin ngẫu nhiên một vai.

<a id="luong-14"></a>

## 14. Cùng bàn chơi nhưng mỗi người thấy dữ liệu riêng

[server/game/view.c:200–206](../server/game/view.c#L200-L206)

```c
void game_publish(const Room *room, int64_t now)
{
    // Không dùng room_broadcast cho game.state vì self khác nhau theo người xem.
    game_send_state(room, room->host, now);
    for (int i = 0; i < ROOM_SEATS; i++)
        game_send_state(room, room->players[i], now);
}
```

Mỗi lần gọi [server/game/view.c:148–176](../server/game/view.c#L148-L176) đều dựng một đối tượng cho viewer cụ thể. `players` được lọc ở [server/game/view.c:5–24](../server/game/view.c#L5-L24). `self` được gắn tại [server/game/view.c:187](../server/game/view.c#L187), nội dung do hàm sau chọn.

[server/game/view.c:60–85](../server/game/view.c#L60-L85)

```c
static json_t *private_view(const Game *game, int64_t user_id)
{
    json_t *self = json_pack("{s:I,s:[]}", "id", (json_int_t)user_id, "actions");
    if (game->phase == FINISHED)
        return self;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (p->id != user_id)
            continue;
        json_object_set_new(self, "role", json_string(game_role_name(p->role)));
        add_role_info(game, p, self);
        if (p->role == WEREWOLF) {
            json_t *allies = json_array();
            json_t *picks = !p->death_round && game->phase == NIGHT ? json_array() : NULL;
            for (int j = 0; j < ROOM_SEATS; j++) {
                const GamePlayer *other = &game->players[j];
                if (i != j && other->id && other->role == WEREWOLF)
                    json_array_append_new(allies, json_integer(other->id));
                if (picks && other->id && !other->death_round && other->role == WEREWOLF)
                    json_array_append_new(picks, json_pack("{s:I,s:I}", "id", (json_int_t)other->id,
                                          "targetId", (json_int_t)other->target_id));
            }
            if (picks)
                json_object_set_new(self, "wolfPicks", picks);
            json_object_set_new(self, "wolfIds", allies);
        }
```

So user_id để tìm đúng người. [server/game/view.c:26–58](../server/game/view.c#L26-L58) xác định thông tin kỹ năng. `wolfIds` là đồng đội, `wolfPicks` chỉ xuất hiện cho Sói sống trong NIGHT. Host không có ghế trùng ID nên không nhận bộ vai riêng của người khác. Khi FINISHED, xem vai công khai trong players.

```mermaid
sequenceDiagram
    participant H as Host
    participant S as C Server
    participant B as B
    participant C as C
    H->>S: game.start
    S-->>H: ok
    S-->>H: game.state theo host
    S-->>B: game.state có self của B
    S-->>C: game.state có self của C
    B->>S: state.get khi quay lại tab
    S-->>B: ok rồi game.state mới cho B
```

**Thử.** Đổi tab rồi quay lại. [web/js/room.js:402–404](../web/js/room.js#L402-L404) gửi state.get, [server/room/room.c:577–583](../server/room/room.c#L577-L583) trả bản hiện tại cho người hỏi. So phaseId, self, players ở hai máy. remainingMs có thể lệch. Xem trong Messages vì chỉ ẩn CSS vẫn để lộ dữ liệu đã gửi xuống máy.

<a id="luong-15"></a>

## 15. Chuyển ngày đêm và đồng hồ

[server/room/room.c:337–354](../server/room/room.c#L337-L354)

```c
        if (game_advance(g, now)) {
            if (g->phase == LOBBY) {
                sodium_memzero(r->tickets, sizeof(r->tickets));
                if (r->host)
                    publish_state(r);
                else
                    close_room(r);
                continue;
            }
            game_publish(r, now);
        }
        int64_t due = g->deadline_ms;
        if (g->empty_timeout_ms && g->empty_timeout_ms < due)
            due = g->empty_timeout_ms;
        if (due - now < max_wait)
            max_wait = (int)(due - now);
    }
    return max_wait;
```

Mỗi lượt, room_tick so thời điểm của từng ván. Nếu hạn gần nhất còn 80 ms và giới hạn chờ đang là 500 ms, nó hạ thời gian chờ còn 80 ms. Một socket có dữ liệu vẫn đánh thức poll sớm hơn. [server/game/game.c:142–183](../server/game/game.c#L142-L183) xử lý mốc tới hạn, dùng hạn cũ khi tiến qua pha thường để giảm trôi thời gian. [server/game/game.c:12–22](../server/game/game.c#L12-L22) ánh xạ tên bên C WITCH_TURN thành WITCH trên mạng.

[web/js/game.js:285–308](../web/js/game.js#L285-L308)

```javascript
  function tick() {
    const left = Math.max(0, deadline - performance.now());
    const seconds = Math.ceil(left / 1000);
    $("#clock").classList.toggle("urgent", seconds <= 5 && seconds > 0);
    const pad = number => String(number).padStart(2, "0");
    $("#clock").textContent = pad(Math.floor(seconds / 60)) + ":" + pad(seconds % 60);
    $("#progress").style.transform = "scaleX(" + left / current.durationMs + ")";
    // Chỉ server quyết định khi nào chuyển pha.
    if (!left) {
      chat(false, "Đang chuyển pha…");
      for (const button of document.querySelectorAll(".pick, #choice-controls button, #skip")) button.disabled = true;
    }
  }

  function render(state, send) {
    sendCommand = send;
    hidden = hiddenGameId === state.gameId;
    if (current?.phaseId !== state.phaseId) $("#text").value = "";
    current = state;
    deadline = performance.now() + state.remainingMs;
    const night = state.phase === "NIGHT" || state.phase === "WITCH";
    $("#waiting").dataset.time = night ? "night" : "day";
    document.body.dataset.sky = night ? "night" : state.phase === "DAWN" ? "dawn" : "day";
    $("#waiting").dataset.phase = state.phase;
```

C gửi `remainingMs` bằng chênh lệch hạn và hiện tại. JS cộng vào đồng hồ riêng của trình duyệt. Ví dụ nhận 3200 ms tại mốc 50000 thì hạn cục bộ là 53200. Tại mốc 50900 còn 2300 ms, làm tròn lên hiện 3 giây. [web/js/game.js:309–324](../web/js/game.js#L309-L324) cập nhật giao diện mỗi 100 ms. Các thuộc tính data-time và data-sky giúp đổi cảnh. Không cần gói mạng mỗi 100 ms.

**Thử.** Quan sát nhiều lần số giây thay đổi giữa hai game.state. Mạng trễ có thể khiến đồng hồ web lạc quan hơn server. Khi về 0, JS khóa nút chờ tin. Chỉ server quyết định thao tác tới kịp hay không.

<a id="luong-16"></a>

## 16. Chọn mục tiêu ban đêm và nhận kết quả

[web/js/game.js:167–174](../web/js/game.js#L167-L174)

```javascript
  function choose(action, targetId) {
    if (!current || performance.now() >= deadline) return;
    const { gameId, phaseId } = current;
    if (current.phase === "VOTE")
      sendCommand("game.vote", { gameId, phaseId, targetId });
    else if (!hidden)
      sendCommand("game.action", { gameId, phaseId, action, targetId });
  }
```

`sendCommand` được gán lúc render. Trong VOTE nút chọn đi sang lệnh riêng. Ở đêm, [web/js/game.js:191–224](../web/js/game.js#L191-L224) dựng nút theo thông tin server cho phép. Ví dụ Sói chọn một tài khoản có id 42.

```json
{"v":1,"id":"r12","type":"game.action","data":{"gameId":"g12345678abcdef01","phaseId":1,"action":"WOLF_PICK","targetId":42}}
```

[server/room/room.c:507–529](../server/room/room.c#L507-L529)

```c
    } else if (json_unpack(data, "{s:s,s:I,s:s,s:I!}", "gameId", &game_id, "phaseId", &phase_id,
                           "action", &action, "targetId", &target_id)) {
        return "INVALID_COMMAND";
    }
    int64_t now = connection_time_ms();
    if (strcmp(g->id, game_id) || g->phase_id != phase_id || now >= g->deadline_ms)
        return "STALE_PHASE";
    const char *error = vote ? vote_choose(g, c->user_id, target_id) :
                               night_choose(g, c->user_id, action, target_id);
    if (error)
        return error;
    room_ok(c, id, json_pack("{s:b}", "accepted", 1));
    if (vote) {
        game_publish_votes(c->room);
    } else if (g->phase == NIGHT && g->players[game_seat(g, c->user_id)].role == WEREWOLF) {
        for (int i = 0; i < ROOM_SEATS; i++) {
            if (g->players[i].role == WEREWOLF && !g->players[i].death_round)
                game_send_state(c->room, c->room->players[i], now);
        }
    } else {
        game_send_state(c->room, c, now);
    }
    return NULL;
```

Đọc từ trên xuống. Đúng kiểu dữ liệu mới được so sánh gameId, phaseId và hạn. `night_choose` nhận ID người ra lệnh từ chính kết nối. Nếu hàm trả chuỗi lỗi, không xếp ok. Khi thành công, Sói sống được cập nhật lựa chọn của đàn, kỹ năng riêng khác chỉ cập nhật người thao tác. `accepted` xác nhận đã ghi lựa chọn ở thời điểm hiện tại.

| Lệnh trên dây | Kiểm tra ở [server/game/night.c:11–57](../server/game/night.c#L11-L57) | Khi chốt |
|---|---|---|
| WOLF_PICK | Sói sống, không chọn Sói | Cộng phiếu theo ghế |
| SEER_CHECK | Tiên Tri, không tự soi | Lưu kết quả để dựng phần riêng |
| GUARD | Bảo Vệ, tránh mục tiêu đêm trước | Trong C tên enum là PROTECT |
| HEAL | Pha WITCH, còn thuốc và đúng nạn nhân | Hủy nạn nhân bị cắn |
| POISON | Pha WITCH, còn độc, không tự chọn | Ghi người bị độc |
| CANCEL | Có hành động, targetId bằng 0 | Xóa lựa chọn trước khi chốt |

[server/game/night.c:69–88](../server/game/night.c#L69-L88) gom lựa chọn khi hết đêm chính. Đặc biệt chú ý đoạn cập nhật luật hòa của Sói.

[server/game/night.c:90–106](../server/game/night.c#L90-L106)

```c
    // Chỉ bốc thăm giữa các mục tiêu cùng dẫn đầu và có phiếu.
    int highest = 0, count = 0;
    int64_t leaders[ROOM_SEATS];
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (!votes[i])
            continue;
        if (votes[i] > highest) {
            highest = votes[i];
            count = 0;
        }
        if (votes[i] == highest)
            leaders[count++] = game->players[i].id;
    }
    // Bảo Vệ chặn mục tiêu đã chốt, không bốc lại người khác.
    int64_t victim = count ? leaders[randombytes_uniform(count)] : 0;
    game->victim_id = victim == game->last_guard_id ? 0 : victim;
}
```

Khi gặp mức cao hơn, đặt lại count để bỏ nhóm cũ. Các ghế bằng mức cao nhất và có phiếu mới vào leaders. Nếu Sói chia 1–1, chỉ hai người này có thể được chọn. Không phiếu thì victim bằng 0. Bảo Vệ chặn sau khi chọn, không bốc lại. [server/game/night.c:108–131](../server/game/night.c#L108-L131) xử lý thuốc rồi ghi nhận kết quả. [server/game/view.c:177–186](../server/game/view.c#L177-L186) phát danh sách tử vong theo ghế, tránh lộ thứ tự chọn.

**Thử.** Dùng `make test-night` kiểm tra ràng buộc. Khi chơi thật, so sánh game.state của người có kỹ năng với host trước và sau khi chọn. Hết pha mới xem kết quả chung. Một lần chơi không đủ để kết luận xác suất.

<a id="luong-17"></a>

## 17. Chat riêng giữa các Sói

Cùng nút và lệnh `chat.send` như mục 11. Trong NIGHT hoặc WITCH, [server/room/chat.c:32–58](../server/room/chat.c#L32-L58) kiểm tra người gửi là Sói còn sống và bắt buộc cặp định danh pha. Nếu một tin đêm đi muộn tới DISCUSS, cặp cũ làm lệnh bị từ chối thay vì rơi vào kênh chung.

[server/room/chat.c:20–30](../server/room/chat.c#L20-L30)

```c
static void send_private(const Room *room, json_t *message, bool dead)
{
    json_object_set_new(message, "channel", json_string(dead ? "DEAD" : "WOLVES"));
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &room->game.players[i];
        bool member = dead ? p->death_round != 0 : p->role == WEREWOLF && !p->death_round;
        if (room->players[i] && member)
            room_event(room->players[i], "chat.message", json_incref(message));
    }
    json_decref(message);
}
```

C đọc role và death_round trên mô hình game, rồi mới lấy socket từ room ở cùng chỉ số. Khi dead là false, chỉ Sói còn sống được gửi sự kiện. Host ở ngoài mảng. [web/js/room.js:194–208](../web/js/room.js#L194-L208) gắn nhãn theo channel WOLVES, không tự tính ai là Sói để lọc tin.

**Thử.** Ở ván từ bảy ghế, quan sát hai Sói sống và một người khác. Kiểm tra người ngoài không có frame chat.message chứa nội dung thử. Phân biệt với wolfPicks là dữ liệu chọn mục tiêu trong game.state.

<a id="luong-18"></a>

## 18. Bỏ qua thảo luận

[web/js/interactions.js:40–59](../web/js/interactions.js#L40-L59)

```javascript
  function showSkip() {
    const skip = state.skip;
    $("#skip-panel").hidden = !skip;
    if (!skip) return;
    const me = state.players.find(p => p.id === state.self.id);
    const agreed = skip.seats.includes(me?.seat);
    $("#skip-count").textContent = skip.seats.length + "/" + skip.required + " đồng ý · Cần 75% người sống";
    const button = $("#skip");
    button.hidden = !me?.alive;
    button.disabled = false;
    button.textContent = agreed ? "Hủy đồng ý" : "Bỏ qua thảo luận";
    button.setAttribute("aria-pressed", String(agreed));
    button.onclick = () => send("game.skip", { gameId: state.gameId, phaseId: state.phaseId, agree: !agreed });
  }

  function receiveSkip(data) {
    if (!state?.skip || data.gameId !== state.gameId || data.phaseId !== state.phaseId) return;
    state.skip = data.skip;
    showSkip();
  }
```

Mỗi lần vẽ, JS lấy danh sách ghế đồng ý, đặt nhãn và gửi `agree` là giá trị mong muốn. [server/room/room.c:466–484](../server/room/room.c#L466-L484) kiểm tra còn sống, pha DISCUSS và cài đặt. Mỗi người có một cờ. Gửi cùng giá trị hai lần không làm tăng hai phiếu.

[server/room/room.c:485–494](../server/room/room.c#L485-L494)

```c
    if (game_skip_ready(g)) {
        // Bắt đầu bỏ phiếu ngay, giữ trọn thời lượng VOTE.
        g->deadline_ms = now;
        game_advance(g, now);
        game_publish(c->room, now);
    } else if (changed) {
        game_publish_skips(c->room);
    }
    return NULL;
}
```

[server/game/game.c:122–140](../server/game/game.c#L122-L140) tính `(3 * alive + 3) / 4` với phép chia nguyên, tức làm tròn lên 75%. Bảy người cần sáu. Người sống mất kết nối vẫn được tính. Khi chưa đủ và có thay đổi, [server/game/view.c:91–105](../server/game/view.c#L91-L105) phát game.skips. Khi đủ, gán hạn hiện tại và chuyển ngay, phát game.state của VOTE với thời lượng đầy đủ.

**Thử.** Trong demo có 5/6 đồng ý, B bấm lần quyết định. Tìm ok và pha VOTE. Không đòi phải nhìn thấy một frame game.skips ghi 6/6 trước đó.

<a id="luong-19"></a>

## 19. Bỏ phiếu công khai, đổi phiếu, rút và chốt

Ví dụ B bấm người có tài khoản 42 ngồi ghế 3. [web/js/game.js:167–174](../web/js/game.js#L167-L174) gửi ID tài khoản.

```json
{"v":1,"id":"r20","type":"game.vote","data":{"gameId":"g12345678abcdef01","phaseId":5,"targetId":42}}
```

[server/game/vote.c:4–21](../server/game/vote.c#L4-L21)

```c
const char *vote_choose(Game *game, int64_t voter_id, int64_t target_id)
{
    int seat = game_seat(game, voter_id);
    if (game->phase != VOTE || game->vote_closed || seat < 0 || game->players[seat].death_round)
        return "FORBIDDEN";

    // Mỗi ghế chỉ giữ một phiếu. Mã 0 rút phiếu đã gửi.
    GamePlayer *voter = &game->players[seat];
    if (!target_id && voter->vote_id) {
        voter->vote_id = 0;
        return NULL;
    }
    int target = game_seat(game, target_id);
    if (target < 0 || target == seat || game->players[target].death_round)
        return "INVALID_TARGET";
    voter->vote_id = target_id;
    return NULL;
}
```

`vote_id` là một ô trên người bỏ phiếu. Ghi đè đổi phiếu. Gửi 0 khi đã có phiếu để rút. [server/room/room.c:511–521](../server/room/room.c#L511-L521) xác nhận rồi gọi game_publish_votes.

[server/game/vote.c:23–40](../server/game/vote.c#L23-L40)

```c
Ballot vote_snapshot(const Game *game)
{
    Ballot ballot = {.round = game->round, .skipped = game_skip_ready(game)};
    int alive = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (!p->id || p->death_round) {
            ballot.targets[i] = -1;
            continue;
        }
        alive++;
        int target = game_seat(game, p->vote_id);
        if (target >= 0 && target != i && !game->players[target].death_round)
            ballot.targets[i] = target + 1;
    }
    ballot.required = alive / 2 < 2 ? 2 : alive / 2;
    return ballot;
}
```

Ví dụ ghế 1 chọn ghế 3 thì `targets[0] = 3`. Giá trị -1 là ghế trống hoặc người chết, 0 là người còn sống không có lựa chọn hợp lệ. Đặt tên khác nhau cho chỉ số người bầu và giá trị người bị bầu khi đọc vòng for.

[server/game/view.c:123–130](../server/game/view.c#L123-L130)

```c
void game_publish_votes(const Room *room)
{
    const Game *g = &room->game;
    Ballot ballot = vote_snapshot(g);
    // Chỉ gửi phiếu công khai, không phát tán self hoặc hành động ban đêm.
    room_broadcast(room, "game.votes", json_pack("{s:s,s:I,s:o}", "gameId", g->id,
                   "phaseId", (json_int_t)g->phase_id, "ballot", ballot_json(&ballot)));
}
```

Sự kiện chỉ chứa dữ liệu công khai. [web/js/game.js:148–161](../web/js/game.js#L148-L161) nhận thay đổi và [web/js/game.js:98–146](../web/js/game.js#L98-L146) dựng lại bảng. [server/game/vote.c:42–76](../server/game/vote.c#L42-L76) chốt khi hết giờ, đếm từ ảnh chụp trước khi loại. Ngưỡng là số lớn hơn giữa 2 và phần nguyên của số sống chia 2. Bảy người cần 3, không cần 4. Không phiếu cho NO_VOTES, đồng hạng cho TIE, dẫn đầu duy nhất nhưng thiếu ngưỡng cho INSUFFICIENT, đủ thì ELIMINATED. Hòa ban ngày không bốc thăm. [server/game/view.c:165–174](../server/game/view.c#L165-L174) đưa cả ballot hiện hành khi đang bỏ phiếu và lịch sử nếu có vào bản đồng bộ.

**Thử.** Chọn, đổi rồi rút trước hạn. Ở máy khác kiểm tra cùng một phần tử targets thay đổi. Chuyển tab rồi trở lại để so sánh với ballot trong game.state.

<a id="luong-20"></a>

## 20. Chat người chết và nhật ký

[web/js/interactions.js:122–155](../web/js/interactions.js#L122-L155) điều khiển giao diện kênh. [web/js/room.js:427–436](../web/js/room.js#L427-L436) gửi `chat.dead` mang text, gameId, phaseId. Người chơi chọn kênh, server quyết định có được dùng không.

[server/room/chat.c:34–48](../server/room/chat.c#L34-L48)

```c
    const Game *g = &c->room->game;
    bool wolves = g->phase == NIGHT || g->phase == WITCH_TURN;
    const char *text;
    if (dead) {
        int seat = game_seat(g, c->user_id);
        if (g->phase == LOBBY || g->phase == FINISHED || !g->settings.dead_chat ||
            seat < 0 || !g->players[seat].death_round)
            return "CHAT_CLOSED";
    } else if (g->phase != LOBBY) {
        int seat = game_seat(g, c->user_id);
        if (seat < 0 || g->players[seat].death_round ||
            (wolves ? g->players[seat].role != WEREWOLF :
                      (g->phase != DISCUSS && g->phase != VOTE)))
            return "CHAT_CLOSED";
    }
```

Ở nhánh dead, một điều kiện sai là đủ để trả CHAT_CLOSED. [server/room/chat.c:20–30](../server/room/chat.c#L20-L30) gửi riêng cho ghế có death_round khác 0 và còn kết nối. Người chết vẫn có thể nhận thông tin công khai mà cả phòng được xem. Tin DEAD chỉ tới nhóm người chết. Hết ván đóng kênh này. [web/js/interactions.js:61–100](../web/js/interactions.js#L61-L100) dựng nhật ký từ trạng thái công khai, do đó không thể dùng nhật ký để suy ra toàn bộ nội dung chat riêng.

**Thử.** Sau khi ghế 07 bị loại, gửi một câu dễ nhận biết. B nhận lại tin có channel DEAD. Host không có tin đó dù vẫn thấy kết quả bỏ phiếu.

<a id="luong-21"></a>

## 21. Xác định thắng, trả kết quả và quay về phòng

[server/game/game.c:33–48](../server/game/game.c#L33-L48)

```c
Winner game_winner(const Game *game)
{
    int wolves = 0, village = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (!p->id || p->death_round)
            continue;
        if (p->role == WEREWOLF)
            wolves++;
        else
            village++;
    }
    if (!wolves)
        return village ? VILLAGE_WIN : DRAW;
    return wolves >= village ? WOLVES_WIN : ONGOING;
}
```

Đếm ghế có người còn sống. Không còn Sói thì làng thắng nếu còn dân, không ai sống thì hòa. Nếu còn Sói và số Sói ít nhất bằng phe làng, Sói thắng. [server/game/game.c:153–168](../server/game/game.c#L153-L168) gọi sau xử lý thuốc hoặc phiếu. Pha công bố bình minh hoặc tổng kết được hiển thị trước khi chuyển FINISHED.

[server/game/view.c:187–198](../server/game/view.c#L187-L198)

```c
    json_object_set_new(state, "self", private_view(game, viewer->user_id));
    if (game->vote_closed)
        json_object_set_new(state, "voteResult", vote_result(game));
    if (game->phase == FINISHED) {
        const char *winner = game->winner == VILLAGE_WIN ? "VILLAGE" :
                             game->winner == WOLVES_WIN ? "WOLVES" : "DRAW";
        json_object_set_new(state, "winner", json_string(winner));
        room_event(viewer, "game.result", state);
    } else {
        room_event(viewer, "game.state", state);
    }
}
```

`game.result` mang trạng thái và winner. [web/js/room.js:381–384](../web/js/room.js#L381-L384) dùng cùng renderRoom. Sau thời gian FINISHED, [server/game/game.c:148–152](../server/game/game.c#L148-L152) xóa Game, [server/room/room.c:337–346](../server/room/room.c#L337-L346) xóa vé, về phòng chờ nếu host còn kết nối hoặc đóng phòng. `game.stop` tại [server/room/room.c:560–576](../server/room/room.c#L560-L576) là nhánh host hủy ván đang diễn ra, trả về phòng chờ không có kết quả thắng.

**Thử.** So sánh một ván kết thúc tự nhiên với ván bị hủy. Tìm game.result, winner và room.state. Đừng dùng nút hủy khi muốn minh họa điều kiện thắng.

<a id="luong-22"></a>

## 22. Mất mạng rồi quay lại đúng ghế

[web/js/auth.js:86–101](../web/js/auth.js#L86-L101)

```javascript
function trackGame(type, data, id) {
  if (ticketRequest && id === ticketRequest.id) {
    if (type === "ok") resume = { gameId: ticketRequest.gameId, ticket: data.ticket };
    ticketRequest = null;
    return true;
  }
  if (type === "room.state" || type === "room.closed" || type === "game.result")
    resume = ticketRequest = null;
  if (type === "game.state" && resume?.gameId !== data.gameId &&
      ticketRequest?.gameId !== data.gameId && pending?.type !== "auth.logout") {
    const id = String(++sequence);
    ticketRequest = { id, gameId: data.gameId };
    socket.send(JSON.stringify({ v: 1, id, type: "auth.ticket", data: { gameId: data.gameId } }));
  }
  return false;
}
```

Khi có game.state, JS xin auth.ticket nếu chưa có vé hoặc yêu cầu tương ứng. [server/room/room.c:138–153](../server/room/room.c#L138-L153) tạo 32 byte ngẫu nhiên và chuyển sang 64 ký tự hex. Vé lưu trong biến JS. Server đặt expires bằng 0 khi phiên còn hoạt động. Xem [hằng số thời gian](../server/room/room.h).

[server/room/room.c:223–242](../server/room/room.c#L223-L242)

```c
    Ticket *ticket = ticket_for(c);
    c->room = NULL;
    if (r->game.phase != LOBBY) {
        // Trong ván chỉ tháo socket. Ghế và vai gắn với tài khoản.
        int64_t now = connection_time_ms();
        if (ticket && ticket->value[0])
            ticket->expires = now + RESUME_MS;
        if (r->host == c)
            r->host = NULL;
        bool empty = !r->host;
        for (int i = 0; i < ROOM_SEATS; i++) {
            if (r->players[i] == c)
                r->players[i] = NULL;
            if (r->players[i])
                empty = false;
        }
        if (empty)
            r->game.empty_timeout_ms = now + RESUME_MS;
        game_publish(r, now);
        return;
```

Khi phát hiện ngắt trong ván, C tháo socket và tính hạn vé từ thời điểm này, giữ GamePlayer. Nếu toàn bộ phòng trống còn có hạn dọn phòng. [web/js/auth.js:163–185](../web/js/auth.js#L163-L185) đặt lịch mở socket mới, riêng mã 4001 dừng thử vì tài khoản đã đăng nhập nơi khác.

```mermaid
sequenceDiagram
    participant B as Trang B còn mở
    participant S as Server
    B->>S: auth.ticket với gameId
    S-->>B: ok kèm vé
    Note over S: Phát hiện mất kết nối và đặt hạn 120 giây
    B->>S: Kết nối TCP mới và nâng cấp
    S-->>B: hello
    B->>S: auth.resume với gameId và vé
    S-->>B: ok nếu vé hợp lệ
    S-->>B: game.state hiện tại
```

[server/room/room.c:292–324](../server/room/room.c#L292-L324) tìm ván, so vé, kiểm tra SESSION_ACTIVE và RESUME_EXPIRED. [server/room/room.c:267–290](../server/room/room.c#L267-L290) gắn lại bằng ID. [server/protocol/command.c:173–179](../server/protocol/command.c#L173-L179) phát lại trạng thái khi thành công. Đồng hồ ván vẫn chạy. Nếu tab bị tải lại mất biến JS, đăng nhập bằng tài khoản có thể tìm lại ghế qua [server/protocol/command.c:202–206](../server/protocol/command.c#L202-L206) khi ván còn tồn tại. Hạn vé và thời gian tồn tại của ghế là hai khái niệm khác nhau.

**Thử.** Dùng demo-reconnect ở tài liệu 3. So sánh hai lần 101 và ID người dùng, ghế, gameId sau khi quay lại. Không chụp vé thật. Tắt hẳn server sẽ mất phòng trong RAM.

<a id="luong-23"></a>

## 23. Nhiều phòng đồng thời

[server/room/room.c:326–337](../server/room/room.c#L326-L337)

```c
int room_tick(int64_t now, int max_wait)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        Game *g = &r->game;
        if (g->phase == LOBBY)
            continue;
        if (g->empty_timeout_ms && now >= g->empty_timeout_ms) {
            close_room(r);
            continue;
        }
        if (game_advance(g, now)) {
```

`rooms[i]` chứa game và hạn riêng. `Connection.room` tìm phòng từ phiên. `Room.players[i]` tìm kết nối từ ghế. `Game.players[i]` giữ thông tin chơi khi socket mất. [server/net/loop.c:193–227](../server/net/loop.c#L193-L227) dùng một vòng sự kiện chung, [server/room/room.c:348–354](../server/room/room.c#L348-L354) chọn thời gian chờ sớm nhất.

**Ví dụ tính tay.** Phòng X còn 250 ms, Y còn 80 ms. Chờ tối đa 80 ms. Sau 20 ms có chat của X, poll có thể trả sớm. Xử lý xong, tính lại theo thời gian thực, Y còn xấp xỉ 60 ms nếu chi phí nhỏ. Không ngủ 250 ms riêng cho X. Nếu một hàm trong vòng lặp chạy quá lâu thì cả hai phòng đều bị ảnh hưởng.

**Thử.** A và D tạo hai phòng trong chế độ thường. B, C vào hai phòng khác nhau. Gửi chuỗi đánh dấu duy nhất ở mỗi phòng. Kiểm tra theo socket ở cả bốn cửa sổ, gồm cả việc không xuất hiện tin chéo. Dùng `make test-load` để kiểm tra thông lượng riêng, không dùng thông lượng thay cho kiểm tra quyền.

<a id="luong-24"></a>

## 24. Chơi qua Internet

[scripts/online.py:127–140](../scripts/online.py#L127-L140)

```python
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
```

Trong `make online`, script chọn cổng cục bộ, chạy cloudflared, lấy hostname để gọi server C với --tunnel rồi kiểm tra trước khi in link và QR. Xem [scripts/online.py:58–108](../scripts/online.py#L58-L108). Trình duyệt truy cập HTTPS nên [web/js/auth.js:161](../web/js/auth.js#L161) tạo WSS trên cùng host. [server/net/http.c:153–225](../server/net/http.c#L153-L225) kiểm tra thông tin yêu cầu. Sau khi nâng cấp, đường xử lý chat ở mục 11 vẫn giữ nguyên.

```text
Điện thoại → HTTPS/WSS → Cloudflare → tunnel → cloudflared
                                             ↓ HTTP/WS loopback
                                       C Server trên WSL
```

Ở cách triển khai này, kết nối công khai kết thúc TLS tại Cloudflare. Đoạn loopback tới tiến trình C dùng HTTP/WS. Với `make run-tls`, [server/net/tls.c:16–45](../server/net/tls.c#L16-L45) cấu hình OpenSSL ngay ở C. Hai đường triển khai có vị trí xử lý TLS khác nhau. Mã QR chỉ chứa URL. Người chơi vẫn đăng nhập và vào phòng.

**Thử.** Xem [hướng dẫn Internet](internet.md). Mở cùng link trên máy Wi-Fi và điện thoại dùng dữ liệu di động. Kiểm tra chat hai chiều, mã phòng và chuyển pha. Khi trang tải được nhưng không có hello, kiểm tra yêu cầu /ws và hostname của lần chạy hiện tại. `make online` lưu tài khoản và avatar ở SQLite, `make online-demo` dùng RAM. Cả hai đều cần server đang chạy để giữ ván.

## Tự lần một chức năng khác

Tìm chuỗi type trong web/js, lần tới [server/protocol/command.c:137–192](../server/protocol/command.c#L137-L192) và [server/room/room.c:532–600](../server/room/room.c#L532-L600). Ghi lại bốn cột gồm người gửi, điều kiện bị từ chối, dữ liệu C thay đổi và tập người nhận. Tìm đúng chuỗi sự kiện trả về ở [web/js/room.js:348–397](../web/js/room.js#L348-L397) rồi đặt breakpoint tại hàm vẽ. Cuối cùng kiểm tra một máy hợp lệ và một máy không thuộc tập nhận. Dùng [bộ câu hỏi](03-on-tap-va-bao-ve.md) để tập kể lại khi đã đóng mã nguồn.
