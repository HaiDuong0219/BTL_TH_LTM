# 1. Lập trình mạng qua mã nguồn Ma Sói

[24 luồng chức năng](02-luong-hoat-dong-24-chuc-nang.md) · [Ôn tập và demo](03-on-tap-va-bao-ve.md) · [Trang dự án](../README.md)

**Câu hỏi dẫn đường.** An nhấn Gửi. Bình không nhấn gì, vậy tại sao máy Bình vẫn hiện tin? Mỗi trình duyệt giữ một kết nối hai chiều với cùng tiến trình C. Máy chủ đọc từ kết nối của An, tìm phòng, chọn người nhận rồi ghi vào từng kết nối. Trình duyệt Bình đã đăng ký hàm xử lý tin đến. Lúc tin đến, hàm đó tạo phần tử HTML mới.

Hãy mở hai cửa sổ VS Code cạnh nhau. Bên trái mở tài liệu này, bên phải mở tệp được dẫn. Nhấn Ctrl+G, nhập số dòng đầu của đoạn. Các liên kết và đoạn trích trong cả ba tài liệu đối chiếu với mã ở [ccaad8f](https://github.com/HaiDuong0219/BTL_TH_LTM/tree/ccaad8f). Các khối C, JS và Python kèm số dòng là trích nguyên văn, có thể bắt đầu giữa hàm. JSON minh họa dùng giá trị giả. Học lần đầu hãy đi từ mục 1 đến 5, sang luồng 11 của tài liệu 2, sau đó quay lại các mục còn lại.

## 1. Từ trình duyệt đến biến trong C

### Bốn khái niệm dễ lẫn

| Khái niệm | Ý nghĩa | Trong lần An mở trang |
|---|---|---|
| Địa chỉ IP | Địa chỉ của một giao diện mạng hoặc địa chỉ đặc biệt | `127.0.0.1` quay về chính máy đang truy cập. Bình ở máy khác cần địa chỉ LAN của máy chủ hoặc URL đường hầm. |
| Port | Số hiệu cổng ở tầng vận chuyển | `8080` là cổng nghe mặc định. Trình duyệt thường được hệ điều hành cấp cổng nguồn tạm. |
| Socket | Đối tượng giao tiếp do hệ điều hành quản lý | Một socket lắng nghe, các socket đã kết nối để trao đổi dữ liệu. |
| File descriptor (fd) | Số nguyên trong bảng mô tả của tiến trình, dùng để tham chiếu đối tượng đang mở | Ví dụ fd 8 của tiến trình C có thể là kết nối An. Con số 8 không xuất hiện như địa chỉ đích trong gói TCP. |

Ví dụ minh họa, hai tab cùng truy cập `127.0.0.1:8080`. Tab A dùng cổng nguồn 51001, tab B dùng 51002. Với TCP, hai bộ (IP nguồn, cổng nguồn, IP đích, cổng đích) khác nhau. Vì vậy cả hai có thể dùng cùng cổng đích. Trình duyệt còn có thể mở các kết nối HTTP riêng để lấy CSS và JS. Số socket đang dùng có thể lớn hơn số người đăng nhập.

**TCP** cung cấp luồng byte có thứ tự, truyền lại khi cần trong lúc kết nối còn hoạt động. Chương trình vẫn phải xử lý đóng kết nối, thời hạn và ranh giới thông điệp. **UDP** giữ ranh giới datagram nhưng không tự đảm bảo giao đủ hay đúng thứ tự. Với tin nhắn, quyết định bỏ phiếu và thao tác theo pha, dự án dùng TCP qua WebSocket. Trình duyệt web thông thường cung cấp API WebSocket, còn phía C trực tiếp tạo socket TCP. Không có lệnh `connect()` dành cho người chơi trong vòng lặp C vì trình duyệt là bên chủ động kết nối.

```text
An                             Máy chủ C                          Bình
JSON → WebSocket → TCP ──► socket A → luật phòng → socket B ──► TCP → WebSocket → JSON → DOM
```

DOM là cây phần tử của trang. Đổi `textContent` hay thêm một nút vào DOM chỉ đổi giao diện ở tab hiện tại. Muốn tab khác cũng đổi, cần truyền dữ liệu và có mã nhận tại tab đó. So sánh bút chì ghi chú chỉ lưu trong tab với phiếu công khai ở tài liệu 2.

### Đọc cú pháp C trước khi đọc mạng

- `Connection *c` là con trỏ tới một cấu trúc. `c->user_id` đọc trường trong cấu trúc được trỏ tới. `&clients[i]` lấy địa chỉ của phần tử thứ i để hàm sửa trực tiếp.
- `size_t` biểu diễn kích thước không âm. `ssize_t` có dấu để `recv` trả cả số byte và -1. Chỉ ép sang `size_t` sau khi đã loại trường hợp âm.
- `a | b` ghép cờ bit. `events & POLLIN` kiểm tra bit đọc. `||` và `&&` là phép logic có thể bỏ qua vế thứ hai. `ok ? x : y` chọn một trong hai biểu thức.
- `!strcmp(a, b)` đúng khi hai chuỗi giống nhau vì `strcmp` trả 0 khi bằng. Trong nhiều hàm dự án, `NULL` nghĩa là không có lỗi, chuỗi khác NULL chính là mã lỗi. Luôn đọc kiểu trả về và chỗ gọi.
- `static` trước hàm ở cấp tệp giới hạn tên hàm trong đơn vị biên dịch. `static` trước biến cục bộ như `next_id` giữ giá trị qua nhiều lần gọi. Tệp .h khai báo kiểu và chữ ký để tệp .c khác dùng.

[server/net/connection.h:10–25](../server/net/connection.h#L10-L25)

```c
enum { MAX_CLIENTS = 128, MAX_MESSAGE = 16384, MAX_HEADER = 8192, MAX_OUTPUT = 32768 };
typedef enum { TCP_ECHO, HTTP, WEBSOCKET, CLOSING } State;

typedef struct {
    State state;
    uint16_t port;
    const char *lan_ip;
    const char *public_host;
    TlsStream tls;
    int64_t deadline;
    bool awaiting_pong;
    uint64_t connection_id;
    int64_t user_id;
    int avatar;
    char username[NAME_MAX_LEN + 1];
    char pending_id[REQUEST_ID_LEN + 1];
```

`state` cho biết phải giải mã theo TCP echo, HTTP hay WebSocket. `connection_id` tăng khi nhận kết nối mới, `user_id` chỉ được gắn sau xác thực hoặc khôi phục. `pending_id` theo dõi yêu cầu tài khoản đang chờ. Một người đăng nhập lại có thể giữ user ID nhưng mang fd, ô mạng và connection ID mới. Ghế 03 cũng không nhất thiết là tài khoản số 3.

**Tự kiểm tra.** Mở hai tab. Nếu cả hai đều dùng 8080, điều gì phân biệt chúng ở tầng TCP? Nếu An thoát và fd 8 được dùng cho Chi, vì sao chỉ so fd là sai? Hãy trả lời bằng hai bộ địa chỉ và `connection_id` trước khi đọc tiếp.

## 2. Máy chủ nhận kết nối như thế nào?

### 2.1. Điểm bắt đầu

Đọc [server/main.c:47–105](../server/main.c#L47-L105). `main` lấy cổng mặc định 8080, đọc tham số, dùng `strtol` và kiểm tra phần dư, giới hạn 0–65535. `--lan`, `--tls`, `--tunnel` chọn cấu hình mạng. `sigaction` gắn SIGINT và SIGTERM với hàm đặt cờ dừng. Tới dòng 103, `server_run` nhận địa chỉ cấu hình và cờ dừng.

Ở [server/net/loop.c:152–190](../server/net/loop.c#L152-L190), trừ chế độ echo thuần, chương trình nạp tài nguyên web và khởi tạo luồng tài khoản trước khi lắng nghe. Khi thử đổi JS mà tải lại trang vẫn thấy bản cũ, hãy nhớ máy chủ đã nạp file vào RAM khi khởi động.

### 2.2. Mở socket nghe

[server/net/loop.c:27–58](../server/net/loop.c#L27-L58)

```c
static int open_listener(const char *ip, uint16_t *port)
{
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        perror("socket");
        return -1;
    }

    int reuse = 1;
    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(*port)
    };
    socklen_t size = sizeof(address);
    if (inet_pton(AF_INET, ip, &address.sin_addr) != 1) {
        fprintf(stderr, "Invalid bind address: %s\n", ip);
    } else if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
        perror("setsockopt");
    } else if (bind(fd, (struct sockaddr *)&address, size) < 0) {
        perror("bind");
    } else if (listen(fd, MAX_CLIENTS) < 0) {
        perror("listen");
    } else if (getsockname(fd, (struct sockaddr *)&address, &size) < 0) {
        perror("getsockname");
    } else {
        // Khi port bằng 0, kernel chọn cổng trống cho bộ test.
        *port = ntohs(address.sin_port);
        return fd;
    }
    close(fd);
    return -1;
}
```

Đọc hàm theo đường thành công trước, sau đó xét từng nhánh lỗi.

| Dòng | Câu hỏi máy chủ giải quyết | Diễn giải |
|---|---|---|
| 27 | Vì sao truyền `uint16_t *port`? | Hàm cần đọc cổng yêu cầu và ghi ngược cổng thực tế cho bên gọi, nhất là khi truyền 0. |
| 29–33 | Tạo loại socket nào? | `AF_INET` là IPv4. `SOCK_STREAM` chọn luồng, giao thức 0 chọn mặc định TCP cho tổ hợp này. `SOCK_NONBLOCK` bật I/O không chặn. `SOCK_CLOEXEC` đóng fd khi thực thi chương trình mới bằng exec. fd hợp lệ có thể bằng 0, nên kiểm tra `< 0`. |
| 35–40 | Địa chỉ nằm ở đâu? | `sockaddr_in` chứa họ địa chỉ, cổng và IP. Các trường không nêu trong initializer được đặt 0. `size` là số byte bộ nhớ của cấu trúc, không phải số ký tự IP. |
| 41–42 | Từ chuỗi sang byte? | `inet_pton` chuyển chuỗi IPv4 thành dạng nhị phân trong `sin_addr`. Giá trị 1 là thành công, 0 là chuỗi sai, -1 là lỗi họ địa chỉ. |
| 43–44 | Vì sao có reuse? | Truyền địa chỉ số nguyên 1 và kích thước của nó cho `SO_REUSEADDR`. Giúp bind lại trong một số tình huống sau khởi động lại. Cổng đang có listener xung đột vẫn có thể báo `EADDRINUSE`. |
| 45–46 | Ai nhận kết nối đến địa chỉ này? | `bind` gắn địa chỉ cục bộ vào socket. Ép sang `struct sockaddr *` vì API dùng chung cho nhiều họ địa chỉ. |
| 47–48 | Ai đợi yêu cầu? | `listen` chuyển sang lắng nghe. Backlog là gợi ý về hàng chờ kết nối chưa được ứng dụng accept, chịu giới hạn kernel. Mảng quản lý client là giới hạn riêng. |
| 49–54 | Biết cổng được cấp bằng cách nào? | `getsockname` ghi địa chỉ thực vào biến. `&size` là tham số vào/ra. `ntohs` chuyển cổng về thứ tự byte máy trước khi in. |
| 56–57 | Nếu khởi tạo dở? | `perror` in thông tin lỗi từ errno ở các nhánh hệ thống. Đóng fd đã mở, trả -1. Nếu không đóng, nhiều lần lỗi có thể làm cạn fd. |

**Ví dụ thứ tự byte.** 8080 = 0x1F90. Hai byte mạng đi theo thứ tự 1F rồi 90. Trên máy little-endian, giá trị số nguyên giữ trực tiếp trong RAM có thứ tự ngược. `htons` chuyển số nguyên 16 bit từ host sang network, `ntohs` làm ngược lại. Không gọi `htons` lên chuỗi JSON chứa số 8080.

### 2.3. Khi một tab kết nối

Trình duyệt và kernel thực hiện bắt tay TCP (SYN, SYN-ACK, ACK). Sau khi có kết nối chờ nhận, listener thường báo đọc được. Dòng 222–223 của [server/net/loop.c:218–226](../server/net/loop.c#L218-L226) gọi `accept_clients` cho listener tương ứng.

[server/net/loop.c:60–82](../server/net/loop.c#L60-L82)

```c
static bool accept_clients(int listener, uint16_t port, const ServerConfig *config)
{
    // Giới hạn số lần accept để các kết nối cũ vẫn được xử lý trong lượt này.
    for (int count = 0; count < ACCEPT_BUDGET; count++) {
        int fd = accept4(listener, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
        if (fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return true;
            if (errno == EINTR || errno == ECONNABORTED)
                continue;
            perror("accept4");
            return false;
        }

        int slot = 1;
        while (slot <= MAX_CLIENTS && sockets[slot].fd >= 0)
            slot++;
        if (slot > MAX_CLIENTS) {
            close(fd);
            continue;
        }
        Connection *c = &clients[slot];
        connection_init(c, port, config->echo);
```

- **63–71.** Mỗi lần gọi hàm này thử tối đa 16 vòng. `accept4` trả fd mới. Hai NULL bỏ qua việc lấy địa chỉ đối tác. Cờ non-blocking được đặt rõ cho socket mới. Hết hàng chờ thì EAGAIN/EWOULDBLOCK là điểm dừng bình thường. Bị tín hiệu ngắt hoặc kết nối vừa hủy thì tiếp tục. Lỗi khác đi theo nhánh báo lỗi của dự án.
- **74–80.** Tìm ô trống trong 1–128. Nếu hết ô, đóng fd mới, giữ các client cũ. Số 16 là ngân sách mỗi lượt mỗi listener. Số 128 là sức chứa ô client.
- **81–90.** [server/net/connection.c:20–28](../server/net/connection.c#L20-L28) đặt sạch bộ nhớ, gán ID mới, chọn HTTP hoặc TCP_ECHO và hạn 5 giây. [server/net/loop.c:83–92](../server/net/loop.c#L83-L92) gắn cấu hình, khởi tạo TLS khi cần và đăng ký POLLIN. Listener còn mở để nhận lượt khác.
- **Khi đóng.** [server/net/loop.c:95–113](../server/net/loop.c#L95-L113) gọi `room_offline` trước khi giải phóng TLS, đóng fd, đặt fd = -1 và xóa Connection. Nếu xóa trước thì mất con trỏ phòng dùng để cập nhật ghế.

**Ghi nhớ chữ ký** (viết gọn theo cách gọi trên Linux, bỏ các định tính không cần thiết). Header được khai báo ở [server/net/loop.c:10–19](../server/net/loop.c#L10-L19). Với hàm trả -1, xem errno ngay sau lần gọi lỗi.

```c
int socket(int domain, int type, int protocol);
int setsockopt(int fd, int level, int optname, const void *value, socklen_t len);
int bind(int fd, const struct sockaddr *addr, socklen_t len);
int listen(int fd, int backlog);
int getsockname(int fd, struct sockaddr *addr, socklen_t *len);
int accept4(int fd, struct sockaddr *addr, socklen_t *len, int flags);
int close(int fd);
```

`socket` và `accept4` trả fd mới khi thành công. Các hàm còn lại trong khối trên trả 0 khi thành công. `accept4` là API Linux dùng với `_GNU_SOURCE` trong dự án. `close` giải phóng tham chiếu của tiến trình, không chứng minh đối phương đã xử lý mọi lệnh.

## 3. Một luồng mạng theo dõi hơn một trăm fd

### 3.1. poll hỏi điều gì?

```c
#include <poll.h>
int poll(struct pollfd *fds, nfds_t nfds, int timeout);
```

`fds` là mảng cần kiểm tra. `nfds` là số phần tử đưa vào, bao gồm các ô fd âm mà poll bỏ qua. `timeout` tính bằng mili giây. 0 kiểm tra ngay, -1 có thể đợi vô hạn. Trả dương là số ô có revents khác 0, không phải số byte hay số bit. Trả 0 khi hết thời gian. Trả -1 khi lỗi.

[server/net/loop.c:21–25](../server/net/loop.c#L21-L25)

```c
enum { LAN_FD = MAX_CLIENTS + 1, AUTH_FD, ACCEPT_BUDGET = 16, POLL_TIMEOUT_MS = 500 };

// Listener cục bộ ở vị trí 0, hai vị trí cuối cho LAN và eventfd.
static struct pollfd sockets[AUTH_FD + 1];
static Connection clients[MAX_CLIENTS + 1];
```

Ô 0 nghe localhost. Ô 1–128 liên kết với `clients[i]`. Ô 129 dành cho LAN. Ô 130 là eventfd nhận tín hiệu từ worker. `AUTH_FD + 1` bằng 131. Ở chế độ không dùng một nguồn nào đó, fd của nó bằng -1.

| Trường / cờ | Ai ghi? | Cách hiểu trong dự án |
|---|---|---|
| `fd` | Ứng dụng | Đối tượng kernel cần theo dõi. Chỉ số mảng i có thể khác fd. |
| `events` | Ứng dụng | Hướng cần chờ ở lượt tới. |
| `revents` | Kernel khi poll trả về | Mặt nạ kết quả. Mã còn bổ sung POLLIN nếu OpenSSL có dữ liệu giải mã sẵn. |
| `POLLIN` | Yêu cầu và kết quả | Có thể thử đọc. Tùy fd mà là accept, nhận byte, EOF hoặc đọc tín hiệu worker. |
| `POLLOUT` | Yêu cầu và kết quả | Có thể thử ghi một phần. Chưa biết sẽ ghi được bao nhiêu. |
| `POLLERR / POLLNVAL` | Kết quả | Lỗi hoặc fd không hợp lệ. Nhánh client kết thúc kết nối. |
| `POLLHUP` | Kết quả | Đầu kia đã ngắt. Có thể vẫn còn dữ liệu. Khi không còn hàng gửi, hàm xử lý vẫn thử đọc. |

### 3.2. Theo dõi một vòng chạy thật

[server/net/loop.c:193–224](../server/net/loop.c#L193-L224)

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
            status = EXIT_FAILURE;
            break;
        }
        if ((sockets[0].revents | sockets[LAN_FD].revents) & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Listener unavailable\n");
            status = EXIT_FAILURE;
            break;
        }

        room_tick(connection_time_ms(), POLL_TIMEOUT_MS);
        process_clients();
        if (sockets[AUTH_FD].revents & POLLIN)
            process_auth_results();
        if (((sockets[0].revents & POLLIN) && !accept_clients(listener, port, config)) ||
            ((sockets[LAN_FD].revents & POLLIN) && !accept_clients(lan, port, config))) {
            status = EXIT_FAILURE;
```

1. **193–196.** Kiểm tra cờ dừng. `room_tick` chuyển các pha đến hạn và tính thời gian chờ. `room_refresh_lobby` chỉ phát khi sảnh thay đổi.
2. **197–203.** Tính lại hướng chờ cho từng client. An có thể vừa làm phát sinh tin cho Bình dù Bình không gửi gì. Nếu chỉ cập nhật fd An, tin của Bình có thể nằm mãi trong RAM.
3. **204–211.** Kernel chờ sự kiện hoặc hết timeout. Tín hiệu làm poll trả -1 với EINTR thì quay lại đầu vòng. Lỗi khác dừng máy chủ. Khi trả 0 chương trình vẫn đi xuống xử lý thời hạn.
4. **212–218.** Lỗi listener làm dừng vòng lặp. Tính giờ lại sau khi ngủ vì trong thời gian chờ có thể đã hết lượt. Một gói tới sát lúc hết hạn có thể bị từ chối theo thời điểm máy chủ xử lý.
5. **219–224.** Duyệt các client, lấy kết quả xác thực rồi nhận kết nối mới. Mỗi socket có bộ đệm riêng. Trong một lượt, nhiều ô có thể sẵn sàng. Luồng mạng cập nhật từng ô theo thứ tự duyệt, không tạo luồng mới cho mỗi lệnh.

**Bài tính.** Tại t = 12.000 ms, phòng A hết pha ở 12.080, B ở 12.650. Mức trần 500 ms. Nếu không còn dữ liệu TLS chờ sẵn thì chờ tối đa min(80, 650, 500) = 80 ms. Nếu An gửi tin sau 10 ms thì có thể thức ngay. Nếu không ai gửi thì hết chờ vẫn xử lý được A. Thời điểm được CPU chạy thực tế có thể muộn hơn hạn.

[server/net/connection.c:46–57](../server/net/connection.c#L46-L57)

```c
short connection_events(const Connection *c)
{
    // Khi đọc cần ghi (bắt tay) hoặc đang ghi dở, ưu tiên hướng OpenSSL yêu cầu.
    if (c->tls.want == POLLOUT || c->tls.retry_bytes)
        return c->tls.want;
    return c->sent < c->length ? POLLOUT : POLLIN;
}

bool connection_pending(const Connection *c)
{
    return c->tls.ssl && c->sent == c->length && !c->tls.want && SSL_pending(c->tls.ssl) > 0;
}
```

`sent < length` nghĩa là còn dữ liệu. Với TCP thường, chương trình ưu tiên ghi và tạm ngừng đọc trên chính kết nối ấy. Nếu luôn hỏi POLLOUT cả lúc không có gì gửi, phần lớn socket rảnh sẽ báo ghi được liên tục khiến vòng lặp chạy tốn CPU. Nhánh TLS phải xét hướng OpenSSL yêu cầu, xem mục 8.

**Khi thầy hỏi vì sao cần cả poll và non-blocking:** poll giúp đợi nhiều nguồn một cách tiết kiệm. Non-blocking giới hạn việc một lời gọi riêng lẻ phải đợi. Trạng thái sẵn sàng có thể thay đổi, và sau khi nhận hết kết nối chờ, vòng accept vẫn thử thêm lần nữa. Không có cờ non-blocking, lần đó có thể giữ luôn luồng mạng.

## 4. Nhận và gửi từng phần

### 4.1. Ba vùng nhớ cho một kết nối

[server/net/connection.h:33–42](../server/net/connection.h#L33-L42)

```c
    unsigned char input[MAX_MESSAGE + 14];
    size_t used;
    unsigned char buffer[MAX_OUTPUT];
    size_t length;
    size_t sent;

    // Một thông điệp WebSocket có thể trải trên nhiều frame.
    unsigned char message[MAX_MESSAGE];
    size_t message_size;
    bool fragmented;
```

| Vùng | Dùng để làm gì? | Ví dụ còn dở |
|---|---|---|
| `input`, `used` | Byte mới đọc nhưng chưa tiêu thụ. Thêm 14 byte cho 2 byte đầu, tối đa 8 byte độ dài mở rộng và 4 byte mặt nạ. | Mới có 1 byte đầu của khung. |
| `message`, `message_size` | Nội dung thông điệp đã bỏ mặt nạ, có thể ghép từ nhiều khung. | Khung đầu đã xong nhưng FIN = 0. |
| `buffer`, `length`, `sent` | Dữ liệu đầu ra, bao gồm phần đầu giao thức. | Có 120 byte trong buffer, đã giao 50 byte cho tầng gửi, còn 70. |

Đừng nhầm các mảng trong C với bộ đệm TCP của kernel. `recv` sao chép từ phía kernel vào bộ nhớ ứng dụng. `send` trên TCP thường nhận byte từ ứng dụng để hệ điều hành tiếp tục truyền. Khi có TLS trực tiếp thì OpenSSL còn giữ trạng thái riêng.

### 4.2. Đọc đúng đến đâu xử lý đến đó

`ssize_t recv(int fd, void *buf, size_t len, int flags)` trong `<sys/socket.h>`. fd đã kết nối, buf là địa chỉ ghi, len là sức chứa cho lần này, flags = 0 dùng chế độ bình thường của fd.

[server/net/connection.c:84–107](../server/net/connection.c#L84-L107)

```c
bool connection_process(Connection *c, int fd, short events)
{
    if (events & (POLLERR | POLLNVAL))
        return false;

    bool tls = c->tls.ssl != NULL;
    bool resume_read = c->tls.want == POLLOUT && !c->tls.retry_bytes;
    if (resume_read || (c->sent == c->length && (events & (POLLIN | POLLHUP)))) {
        bool echo = c->state == TCP_ECHO;
        unsigned char *dst = echo ? c->buffer : c->input + c->used;
        size_t room = echo ? MAX_MESSAGE : sizeof(c->input) - c->used;
        ssize_t n = tls ? tls_read(&c->tls, dst, (int)room) : recv(fd, dst, room, 0);
        if (n < 0)
            return (tls || retry_later()) && !(events & POLLHUP);
        if (!n)
            return false;
        if (echo) {
            c->length = (size_t)n;
            c->sent = 0;
        } else {
            c->used += (size_t)n;
            parse_input(c);
        }
    }
```

- **86–91.** Bỏ kết nối lỗi. Điều kiện `resume_read` cho phép tiếp tục thao tác đọc TLS khi trước đó nó cần ghi. Với TCP thường, chỉ đọc khi hàng gửi rỗng và có POLLIN hoặc POLLHUP.
- **92–95.** Echo thuần ghi thẳng vào mảng dùng để trả lại. HTTP/WS ghi tiếp ở `input + used`, chỉ cho phép ghi vào phần còn trống. `recv` không tự thêm ký tự kết thúc chuỗi.
- **96–99.** n âm phải xét lỗi. [server/net/connection.c:59–62](../server/net/connection.c#L59-L62) coi EINTR (bị tín hiệu ngắt), EAGAIN hoặc EWOULDBLOCK (chưa thể tiến hành) là tạm thời nếu không treo kết nối. Với đọc TCP có kích thước yêu cầu dương, n = 0 báo hết luồng nhận (EOF). Dự án trả false để dọn kết nối.
- **100–106.** n dương chỉ nói có từng ấy byte. Echo chuyển sang gửi. Nhánh web tăng used rồi thử phân tích.

[server/net/connection.c:65–82](../server/net/connection.c#L65-L82)

```c
static void parse_input(Connection *c)
{
    size_t offset = 0;
    while (offset < c->used && c->sent == c->length) {
        unsigned char *data = c->input + offset;
        size_t available = c->used - offset;
        size_t consumed = c->state == HTTP ? http_request(c, data, available)
                                           : ws_receive(c, data, available);
        if (!consumed)
            break;
        offset += consumed;
    }
    if (offset) {
        c->used -= offset;
        memmove(c->input, c->input + offset, c->used);
        sodium_memzero(c->input + c->used, offset);
    }
}
```

**Thử tính bằng tay.** Giả sử khung A dài 12 byte và khung B dài 9 byte, mỗi khung chứa một thông điệp, A sinh phản hồi.

| Lần | Dữ liệu vào | Tình trạng sau khi chạy |
|---|---|---|
| 1 | 5 byte của A | `consumed = 0`, thoát while. `used = 5`. Chưa gọi lệnh. |
| 2 | 7 byte cuối A và cả 9 byte B | `used = 21`. Tiêu thụ 12 byte, A xếp phản hồi. Vòng while dừng vì `sent != length`. |
| Dồn mảng | `offset = 12` | `used = 9`. `memmove` đưa B về đầu, chịu được vùng nhớ chồng lấn. Xóa phần đuôi cũ. |
| Sau khi ghi hết A | Không nhận thêm byte | Dòng 126–127 gọi lại `parse_input`. B được xử lý ngay cả khi kernel không còn gì để báo. |

Giá trị 0 của hàm phân tích thường nghĩa là đợi thêm. Khi khung sai, `fail` cũng trả 0 sau khi xếp khung đóng. Phải đọc cả trạng thái và giá trị trả về. Nếu chỉ xử lý đúng một thông điệp mỗi `recv`, có thể làm mất đuôi B hoặc khiến B chờ một lần gửi tiếp theo không bao giờ đến.

### 4.3. Ghi thiếu và người nhận chậm

`ssize_t send(int fd, const void *buf, size_t len, int flags)`. `const` cho biết vùng cung cấp dữ liệu không bị hàm sửa qua con trỏ đó. `MSG_NOSIGNAL` tránh tín hiệu SIGPIPE ở lần gửi này. Lỗi như EPIPE vẫn phải xử lý.

[server/net/connection.c:109–130](../server/net/connection.c#L109-L130)

```c
    if (c->sent < c->length) {
        const unsigned char *src = c->buffer + c->sent;
        size_t remaining = c->length - c->sent;
        ssize_t n = tls ? tls_write(&c->tls, src, (int)remaining)
                        : send(fd, src, remaining, MSG_NOSIGNAL);
        if (n < 0)
            return (tls || retry_later()) && !(events & POLLHUP);
        if (!n)
            return false;
        c->sent += (size_t)n;
        if (c->sent == c->length) {
            if (c->state == CLOSING) {
                if (tls)
                    SSL_shutdown(c->tls.ssl);
                return false;
            }
            // Có thể còn frame hoàn chỉnh trong RAM dù socket hết dữ liệu.
            if (c->used)
                parse_input(c);
        }
    }
    return true;
```

1. Dòng 109–113 chỉ ghi khi còn dữ liệu. Địa chỉ bắt đầu và số byte còn lại phải thay đổi cùng nhau. Sau khi đọc sinh phản hồi, chương trình có thể thử ghi ngay trong cùng lần gọi, không nhất thiết phải chờ lượt poll mới.
2. Nếu gửi 120 byte và lần một trả 50, `sent = 50`. Lần hai dùng `buffer + 50` và `remaining = 70`. Nếu EAGAIN, giữ 50 để thử lại. Lần ba ghi 70 thì `sent == length`. Gửi lại từ đầu sẽ lặp dữ liệu và có thể phá ranh giới khung.
3. Dòng 119–127 đóng sau khi gửi hết nếu ở CLOSING, còn nếu có byte chưa xử lý thì quay lại parser. Giá trị true của hàm chỉ yêu cầu giữ kết nối.
4. [server/net/websocket.c:43–74](../server/net/websocket.c#L43-L74) dồn phần chưa gửi khi cần chỗ. Nếu không còn đủ chỗ hoặc thông điệp vượt giới hạn, kết nối chuyển CLOSING và hạn tới ngay. Bộ đệm hữu hạn giúp khoanh ảnh hưởng của client chậm, đổi lại client ấy có thể bị ngắt.

**Điểm vấn đáp.** `send` trả 120 không chứng minh Bình đã đọc tin, thậm chí chưa chứng minh mã JS đã chạy. `ok` của An là xác nhận xử lý lệnh từ ứng dụng. Dự án không có xác nhận “đã xem” từ Bình. Có thể tự kiểm tra ghi thiếu ở [test_connection.c](../tests/test_connection.c) và phía đọc chậm ở [test_net.py](../tests/test_net.py).

## 5. Từ HTTP đến thông điệp WebSocket

### 5.1. Vì sao có hai lần GET?

Mở `http://localhost:8080/`. Trình duyệt tải tài nguyên bằng HTTP. Sau đó mã JS mở kết nối WebSocket. Trong dự án, phản hồi file có `Connection: close`. Chính kết nối phục vụ GET /ws được giữ lại sau 101. Không nên nói “socket tải index.html biến luôn thành socket game”.

[server/net/http.c:227–237](../server/net/http.c#L227-L237)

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
```

`memmem` tìm dãy CR LF CR LF trong đúng số byte đang có. Khi chưa có dấu kết thúc và chưa chạm 8 KiB, trả 0 để chờ. Nếu quá giới hạn thì trả 431. Dòng 238–250 kiểm tra ký tự điều khiển, tạo chuỗi kết thúc bằng NUL và gọi `route`. Xem [server/net/http.c:169–225](../server/net/http.c#L169-L225).

- `GET /` ánh xạ thành `/index.html`. `http_load_assets` đọc trước một danh sách cố định. `respond` ghép dòng trạng thái, Content-Type để trình duyệt biết cách đọc nội dung, Content-Length tính bằng byte, rồi chép thân và đặt CLOSING. Xem [server/net/http.c:34–76](../server/net/http.c#L34-L76).
- `GET /ws` kiểm tra các trường yêu cầu nâng cấp. Sai Host bị 403, sai điều kiện nâng cấp hoặc phiên bản bị 426. Origin phải khớp nếu có, bắt buộc ở LAN và khi có public_host. Host là đích yêu cầu, Origin là nguồn trang khởi tạo. Kiểm tra này không thay cho xác thực người chơi.

### 5.2. Bắt tay WebSocket

```http
GET /ws HTTP/1.1
Host: localhost:8080
Origin: http://localhost:8080
Connection: Upgrade
Upgrade: websocket
Sec-WebSocket-Version: 13
Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==

```

Đây là mẫu minh họa định dạng. Trình duyệt tự gửi key mới. [server/net/websocket.c:9–25](../server/net/websocket.c#L9-L25) kiểm tra dạng Base64, nối **chuỗi key** với GUID cố định của WebSocket, tính SHA-1 và mã hóa Base64 kết quả để tạo `Sec-WebSocket-Accept`. Đây là bước của giao thức, không xác thực tài khoản và không mã hóa phiên.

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

- `snprintf` ghi phần HTTP vào buffer. `n` là số byte trước ký tự NUL. Lệnh kế ghi đè vị trí ấy bằng 0x81. Máy chủ có thể chuyển cả HTTP 101 và khung hello trong cùng một lần ghi.
- `0x81` mang FIN = 1 và opcode = 1 (text). `sizeof(hello)-1` bỏ NUL cuối mảng C. `memcpy` chép nội dung JSON. `length` đếm toàn bộ phần cần ghi.
- Trạng thái WEBSOCKET làm lần phân tích sau đi vào `ws_receive`. Mốc 30 giây phục vụ heartbeat. Ở [web/js/auth.js:103–120](../web/js/auth.js#L103-L120), chính tin hello bật trạng thái đã kết nối. Đến đây người dùng còn chưa đăng nhập.

### 5.3. Đọc từng byte của một frame

Một frame là một khung có phần đầu và tải tin (payload). Một thông điệp có thể được chia thành nhiều frame. Độc lập với việc ấy, TCP có thể chia một frame qua nhiều lần đọc.

```text
Ví dụ minh họa một khung text từ client, chỉ để học cách tách byte
81 82 01 02 03 04 49 6B
│  │  └─────────┘ └───┘
│  │     mask      dữ liệu đã áp mặt nạ
│  └─ bit cao bằng 1, 7 bit thấp biểu diễn độ dài 2
└─ FIN = 1, opcode = 1
```

[server/net/websocket.c:138–153](../server/net/websocket.c#L138-L153)

```c
size_t ws_receive(Connection *c, unsigned char *frame, size_t size)
{
    if (size < 2)
        return 0;
    bool fin = (frame[0] & 0x80) != 0;
    unsigned opcode = frame[0] & 15;
    unsigned length_tag = frame[1] & 127;
    if ((frame[0] & 0x70) || !(frame[1] & 0x80) ||
        (opcode > WS_BINARY && opcode < WS_CLOSE) || opcode > WS_PONG)
        return fail(c, 1002);
    if (opcode >= WS_CLOSE && (!fin || length_tag > 125))
        return fail(c, 1002);
    if (opcode < WS_CLOSE && (opcode == WS_CONT) != c->fragmented)
        return fail(c, 1002);
    if (opcode == WS_BINARY)
        return fail(c, 1003);
```

- Hai byte đầu chưa đủ thì đợi. `& 0x80` lấy bit cao. `& 15` lấy 4 bit thấp. `& 127` lấy 7 bit thấp. RSV khác 0, thiếu mask từ client hoặc opcode không phù hợp dẫn tới lỗi giao thức 1002.
- Control frame như Ping, Pong, Close phải kết thúc ngay và dài tối đa 125 byte. Continuation chỉ hợp lệ khi đang ghép thông điệp. Dự án không chấp nhận dữ liệu nhị phân (1003).
- [server/net/websocket.c:155–170](../server/net/websocket.c#L155-L170) xử lý thẻ 126 với hai byte độ dài tiếp theo, 127 với tám byte. Dịch trái 8 bit rồi ghép byte mới để đọc thứ tự mạng. Áp hạn mức **cả thông điệp** 16 KiB, vượt mức trả 1009.

[server/net/websocket.c:169–192](../server/net/websocket.c#L169-L192)

```c
    if (size < offset + 4 + length)
        return 0;

    unsigned char *mask = frame + offset;
    unsigned char *payload = mask + 4;
    for (size_t i = 0; i < length; i++)
        payload[i] ^= mask[i % 4];

    if (opcode >= WS_CLOSE) {
        control(c, opcode, payload, length);
    } else {
        memcpy(c->message + c->message_size, payload, length);
        c->message_size += length;
        c->fragmented = !fin;
        if (fin) {
            if (utf8_valid(c->message, c->message_size))
                command_handle(c);
            else
                fail(c, 1007);
            sodium_memzero(c->message, c->message_size);
            c->message_size = 0;
        }
    }
    return offset + 4 + length;
```

`offset` đang đứng trước 4 byte mask. Với ví dụ trên, `offset = 2`, tổng là 2 + 4 + 2 = 8. Vòng XOR lần lượt lấy 49 hex XOR 01 = 48 hex (H), 6B XOR 02 = 69 hex (i). `i % 4` quay lại đầu mặt nạ sau 4 byte. Đây là quy tắc đóng khung, không cung cấp bí mật. “Hi” hợp lệ ở tầng text nhưng chưa phải JSON hợp lệ của ứng dụng.

Khung điều khiển đi qua `control`, không nối vào JSON. Khung dữ liệu được chép vào `message`. Chỉ khi FIN bằng 1 mới kiểm tra UTF-8 và gọi `command_handle`. UTF-8 sai dẫn đến 1007. Sau đó xóa vùng nhớ và đặt lại độ dài. Ở chiều ngược, [server/net/websocket.c:60–70](../server/net/websocket.c#L60-L70) ghi khung từ server không mask. Máy chủ chỉ cần dạng ngắn và 16 bit do giới hạn 16 KiB.

## 6. JSON quyết định phải gọi hàm nào

[server/protocol/command.c:137–153](../server/protocol/command.c#L137-L153)

```c
void command_handle(Connection *c)
{
    json_t *root = json_loadb((const char *)c->message, c->message_size,
                              JSON_REJECT_DUPLICATES, NULL);
    if (!root) {
        reply(c, NULL, "INVALID_JSON");
        return;
    }

    const char *id = json_string_value(json_object_get(root, "id"));
    const char *type;
    json_int_t version;
    json_t *data;
    if (json_unpack(root, "{s:I,s:s,s:s,s:o!}", "v", &version, "id", &id,
                    "type", &type, "data", &data) ||
        version != 1 || !*id || strlen(id) > REQUEST_ID_LEN || !json_is_object(data)) {
        reply(c, id, "INVALID_COMMAND");
```

`json_loadb` nhận địa chỉ và số byte, tránh giả định có NUL cuối chuỗi. Jansson trả cây JSON hoặc NULL. `JSON_REJECT_DUPLICATES` không chấp nhận khóa trùng. `json_unpack` dùng mẫu `s:I` cho khóa chuỗi và số nguyên kiểu json_int_t, `s:s` cho chuỗi, `s:o` cho đối tượng JSON. Dấu `!` yêu cầu không còn trường thừa. Hàm trả 0 khi khớp, do đó nhánh if ở đây xử lý sai định dạng.

| Trường | Ví dụ | Ai sử dụng? |
|---|---|---|
| `v` | 1 | Hai phía thống nhất phiên bản. |
| `id` | "q17" | Client gắn nhãn từng yêu cầu. Server lặp lại khi phản hồi nếu đọc được ID hợp lệ. |
| `type` | "game.vote" | Bộ điều phối chọn hàm. |
| `data` | Một object | Chứa đúng các tham số của hành động. |
| `gameId` và `phaseId` trong data | "g..." và 5 | Phân biệt ván và lượt. Hai ván khác nhau đều có thể có pha 5. |

```json
{"v":1,"id":"q17","type":"state.get","data":{}}
```

Cùng kết nối nhận một `ok` mang id q17 rồi một sự kiện `game.state` hoặc `game.result`. Sự kiện không mang id yêu cầu. Tin do phòng tự phát cũng có thể xen giữa hoạt động khác. [web/js/room.js:348–397](../web/js/room.js#L348-L397) dùng bảng requests để xử lý phản hồi và dùng type để xử lý sự kiện. [server/protocol/command.c:154–192](../server/protocol/command.c#L154-L192) phân nhánh echo, tài khoản, phòng và ván. Nếu lệnh tài khoản còn chờ, nhánh AUTH_PENDING hạn chế lệnh tiếp theo.

[server/room/room.c:23–43](../server/room/room.c#L23-L43)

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

void room_ok(Connection *c, const char *id, json_t *data)
{
    send_message(c, id, "ok", data);
}

void room_event(Connection *c, const char *type, json_t *data)
{
    send_message(c, NULL, type, data);
}
```

Đọc từ dưới lên. `room_event` truyền id NULL, `room_ok` truyền id thực. `send_message` tạo object, chỉ đính id khi có, chuyển thành byte JSON gọn bằng `json_dumpb`, kiểm tra giới hạn và gọi `ws_frame`. Dòng cuối giảm bộ đếm tham chiếu. Với Jansson, `json_incref` giữ thêm một quyền sở hữu, `json_decref` trả lại một quyền. Mẫu `o` khi đóng gói nhận quyền sở hữu tham chiếu được truyền. Khi phát cùng dữ liệu cho nhiều người, [server/room/room.c:45–53](../server/room/room.c#L45-L53) giữ thêm tham chiếu cho mỗi lần gọi để payload còn hợp lệ cho người tiếp theo.

**Câu hỏi phản biện.** Nếu gửi trực tiếp một con trỏ `Room *` qua mạng thì sao? Địa chỉ chỉ có ý nghĩa trong không gian nhớ của tiến trình này. Cấu trúc còn có con trỏ, padding và dữ liệu riêng. Dự án chọn rõ từng trường, chuyển thành JSON để JavaScript đọc được và loại dữ liệu không được xem.

## 7. Hai luồng phối hợp bằng hàng đợi và eventfd

### 7.1. Vì sao cần thêm luồng dù đã có poll?

poll chờ fd, không tự chia nhỏ phép băm mật khẩu đang chạy trên CPU hay một lệnh SQLite đang chờ khóa. Nếu làm các việc này ngay trong `process_clients`, tin chat của phòng B phải chờ An đăng nhập xong. Do đó có một luồng mạng và một worker tài khoản trong chế độ game. Đây là hai trục độc lập: ghép nhiều fd bằng poll và tách việc tốn thời gian bằng pthread.

```mermaid
sequenceDiagram
    participant M as Luồng mạng
    participant W as Worker
    participant D as SQLite
    M->>W: Chép AuthRequest và signal
    Note over M: Tiếp tục phục vụ các socket khác
    W->>D: Truy vấn hoặc cập nhật
    D-->>W: Kết quả
    W->>M: eventfd_write báo đã xong
    M->>M: poll báo POLLIN, lấy AuthResult và so ID
```

### 7.2. Chiều giao việc

[server/auth/worker.c:62–73](../server/auth/worker.c#L62-L73)

```c
bool worker_submit(const AuthRequest *request)
{
    pthread_mutex_lock(&lock);
    bool accepted = submitted - collected < CAPACITY;
    if (accepted) {
        requests[submitted % CAPACITY] = *request;
        submitted++;
        pthread_cond_signal(&available);
    }
    pthread_mutex_unlock(&lock);
    return accepted;
}
```

`pthread_mutex_lock` giành quyền truy cập phần dùng chung. `submitted - collected` đếm cả tác vụ đang chờ, đang làm và đã xong chưa lấy. Nếu đã đủ 16, trả false cho bên gọi báo SERVER_BUSY. Phép chia lấy dư quay lại ô 0 sau ô 15. Phép gán sao chép cấu trúc yêu cầu thay vì giữ địa chỉ biến cục bộ sắp hết đời. Tăng submitted rồi `pthread_cond_signal` đánh thức luồng đang đợi, cuối cùng mở khóa.

[server/auth/worker.c:25–44](../server/auth/worker.c#L25-L44)

```c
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
```

- **26–31.** Khi chưa có công việc, `pthread_cond_wait` nhả mutex và ngủ, rồi lấy lại mutex trước khi trả về. Dùng while để kiểm tra lại điều kiện sau khi thức. Nếu dừng thì mở khóa trước break.
- **33–38.** Chỉ có một worker, nó lấy ô theo completed. Nhả khóa trước khi băm hoặc truy vấn. Quy tắc giữ chỗ đến khi collected tăng ngăn producer ghi đè ô đang dùng. Xóa dữ liệu yêu cầu sau khi xong.
- **40–43.** Tăng completed dưới khóa để công bố kết quả. Ghi 1 vào eventfd, thử lại khi EINTR. eventfd là bộ đếm do kernel quản lý, poll có thể theo dõi như fd. Dữ liệu tài khoản nằm trong mảng results, không đi qua eventfd.

### 7.3. Trả đúng kết quả

[server/net/loop.c:132–149](../server/net/loop.c#L132-L149)

```c
static void process_auth_results(void)
{
    eventfd_t count;
    if (eventfd_read(sockets[AUTH_FD].fd, &count) < 0)
        return;
    AuthResult result;
    while (worker_result(&result)) {
        for (int i = 1; i <= MAX_CLIENTS; i++) {
            Connection *c = &clients[i];
            if (sockets[i].fd < 0 || c->state != WEBSOCKET ||
                c->connection_id != result.connection_id || strcmp(c->pending_id, result.id))
                continue;
            if (result.action == LOGIN && result.status == AUTH_OK)
                revoke_old_session(result.user_id);
            command_auth_result(c, &result);
            break;
        }
    }
```

`eventfd_read` có thể gộp nhiều lần báo. Vì vậy mã lấy kết quả bằng while đến khi `worker_result` hết việc. Ví dụ A ở ô 3 gửi login q1 rồi ngắt. B nhận ô 3 và cũng dùng id q1. Kiểm tra `connection_id` khác nhau sẽ loại kết quả cũ. Khi LOGIN thành công, `revoke_old_session` thu hồi vé phiên cũ, tháo khỏi phòng và xếp đóng 4001. [server/protocol/command.c:195–216](../server/protocol/command.c#L195-L216) xóa pending_id, gắn tài khoản, hồi phục ghế nếu có rồi trả lời.

**Ba hàm quản lý vòng đời.** [server/auth/worker.c:48–60](../server/auth/worker.c#L48-L60) mở SQLite, tạo eventfd không chặn, tạo pthread chạy `run`. [server/auth/worker.c:75–85](../server/auth/worker.c#L75-L85) chép kết quả và tăng collected. [server/auth/worker.c:87–97](../server/auth/worker.c#L87-L97) đặt cờ dừng, signal để worker đang ngủ thức, join để đợi kết thúc, xóa vùng nhớ, đóng fd và SQLite. Không đóng tài nguyên trước khi worker dừng sử dụng.

### 7.4. Phân biệt lưu dữ liệu và xác thực

[server/auth/account.c:64–76](../server/auth/account.c#L64-L76)

```c
    sqlite3_stmt *stmt = NULL;
    const char sql[] = "INSERT INTO users (username, password_hash) VALUES (?, ?)";
    AuthStatus status = STORAGE_ERROR;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 1, request->username, -1, SQLITE_STATIC) == SQLITE_OK &&
        sqlite3_bind_text(stmt, 2, hash, -1, SQLITE_STATIC) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_DONE)
            status = AUTH_OK;
        else if (sqlite3_extended_errcode(db) == SQLITE_CONSTRAINT_UNIQUE)
            status = NAME_TAKEN;
    }
    sqlite3_finalize(stmt);
    sodium_memzero(hash, sizeof(hash));
```

`sqlite3_prepare_v2` biên dịch mẫu INSERT. Hai dấu ? được gắn lần lượt tên và chuỗi băm, vị trí tính từ 1. `sqlite3_step` chạy câu lệnh, kiểm tra SQLITE_DONE hoặc lỗi trùng. `sqlite3_finalize` giải phóng statement. `SQLITE_STATIC` đòi vùng dữ liệu còn hợp lệ trong lúc SQLite sử dụng. Đừng nhầm `sqlite3_bind_text` (gắn dữ liệu vào truy vấn) với `bind` (gắn địa chỉ cho socket).

[server/auth/account.c:14–49](../server/auth/account.c#L14-L49) chọn Argon2id và mở bảng users, avatars. [server/auth/account.c:80–114](../server/auth/account.c#L80-L114) lấy chuỗi băm rồi gọi `crypto_pwhash_str_verify`. Không tìm thấy tên vẫn dùng dummy_hash để thực hiện bước kiểm tra, kết quả chỉ thành công khi thực sự có hàng và verify trả 0. Băm ở máy chủ không bảo vệ mật khẩu trên đường truyền HTTP thường. Khi demo cục bộ hãy dùng dữ liệu thử và tránh chiếu gói đăng nhập trước lớp.

## 8. Mất mạng, TLS và triển khai

### 8.1. Ba loại thời hạn khác nhau

[server/net/connection.c:30–44](../server/net/connection.c#L30-L44)

```c
bool connection_tick(Connection *c, int64_t now)
{
    if (c->state == TCP_ECHO || now < c->deadline)
        return true;
    if (c->state != WEBSOCKET || c->awaiting_pong)
        return false;

    // Cho phản hồi đang gửi thêm thời gian trước khi phát ping.
    if (c->sent < c->length)
        return now < c->deadline + 10000;
    ws_frame(c, WS_PING, NULL, 0);
    c->awaiting_pong = true;
    c->deadline = now + 10000;
    return true;
}
```

- Kết nối HTTP mới có hạn ban đầu 5 giây. Sau upgrade, mốc heartbeat đầu tiên ở 30 giây. TCP_ECHO bỏ qua nhánh này.
- Đến mốc, nếu đã chờ Pong mà vẫn chưa nhận thì dọn kết nối. Nếu hàng gửi còn dở thì kiểm tra khoảng gia hạn 10 giây tính từ mốc cũ. Nếu hàng rỗng, xếp Ping không có nội dung và đợi 10 giây.
- [server/net/websocket.c:108–135](../server/net/websocket.c#L108-L135) trả Pong theo Ping đến và chỉ xóa chờ khi nhận Pong rỗng phù hợp. Browser xử lý control frame bên dưới API JS. Không cần viết vòng `setInterval` để trả Pong.
- **Hạn pha** lại thuộc từng `Game`. **Hạn nối lại** thuộc vé ghế, bắt đầu khi server nhận biết kết nối đã rời. Không cộng ba con số thành một đồng hồ.

EOF cho thấy đầu kia đã đóng hướng gửi. Reset TCP có thể dẫn đến lỗi socket. Mất sóng không nhất thiết sinh sự kiện ngay nên mới cần heartbeat. [server/room/room.c:218–254](../server/room/room.c#L218-L254) phân biệt rời phòng chờ với rớt mạng trong ván. Một kết nối TCP mới không mang theo phiên cũ. Vé và ID ván thuộc giao thức ứng dụng, xem luồng 22.

### 8.2. Đường đi của byte qua ba môi trường

| Chế độ | Đường đi | Điều phải nhớ |
|---|---|---|
| `make run` | Browser máy chủ → localhost:8080 → C | Địa chỉ loopback chỉ quay về máy đang truy cập. |
| `make run-lan` | Máy bạn → IPv4 Windows → chuyển tiếp TCP khi dùng WSL NAT → listener LAN trong Ubuntu | Phân biệt địa chỉ Windows mà browser điền và IP WSL dùng để bind. Host vẫn là địa chỉ Windows. |
| `make online` | Browser → Cloudflare qua HTTPS/WSS → đường hầm tới cloudflared → HTTP/WS trên loopback → C | URL tạm, cần giữ terminal mở. Không giả định cùng một TCP socket từ điện thoại tới tận C. |
| `make run-tls` | Client → OpenSSL trong server C trên loopback | C tự xử lý chứng thư và TLS. Muốn truy cập từ bên ngoài vẫn cần đường mạng tới dịch vụ. |

NAT dịch địa chỉ giữa các mạng. Trong mô hình LAN của dự án, portproxy nhận kết nối đến IP Windows rồi chuyển tiếp sang cổng của WSL. Firewall quyết định lưu lượng nào được vào. Hai việc này khác nhau. Xem [kịch bản LAN](lan.md), [kịch bản Internet](internet.md) và [server/net/http.c:153–167](../server/net/http.c#L153-L167). Ở chế độ đường hầm, server yêu cầu Host đúng tên công khai và X-Forwarded-Proto là https. Ở TLS trực tiếp, so tên và cổng thực. Origin của lần nâng cấp được kiểm tra riêng.

### 8.3. Vì sao có lúc đọc lại cần chờ ghi?

[server/net/tls.c:49–66](../server/net/tls.c#L49-L66)

```c
static int result(TlsStream *stream, int rc)
{
    stream->want = 0;
    if (rc > 0)
        return rc;
    switch (SSL_get_error(stream->ssl, rc)) {
    case SSL_ERROR_WANT_READ: stream->want = POLLIN; break;
    case SSL_ERROR_WANT_WRITE: stream->want = POLLOUT; break;
    default: return 0;
    }
    return -1;
}

int tls_read(TlsStream *stream, void *buffer, int size)
{
    ERR_clear_error();
    return result(stream, SSL_read(stream->ssl, buffer, size));
}
```

[server/net/tls.c:16–45](../server/net/tls.c#L16-L45) tạo ngữ cảnh chung, tải chứng thư và khóa, rồi tạo SSL riêng trên từng fd. `SSL_read` có thể cần gửi thông tin bắt tay trước khi trả dữ liệu ứng dụng. `SSL_get_error` phân loại WANT_READ hoặc WANT_WRITE. Hàm bao trả -1 để vòng mạng đợi hướng tương ứng. Lỗi khác hoặc đóng được quy về 0 ở lớp này, khác quy ước trực tiếp của recv.

[server/net/tls.c:68–77](../server/net/tls.c#L68-L77) ghi nhớ `retry_bytes` khi phải thử lại SSL_write. Ví dụ lần đầu cần ghi 100 byte, trong lúc chờ có thêm 60 byte của sự kiện khác. Lần thử lại phải giữ phần 100 byte trước. [server/net/connection.c:54–57](../server/net/connection.c#L54-L57) kiểm tra `SSL_pending` vì OpenSSL có thể đã giải mã dữ liệu còn trong RAM dù fd kernel chưa báo thêm byte.

## 9. Đọc kết quả đo để trả lời đúng câu hỏi

[tests/test_load.py:33–53](../tests/test_load.py#L33-L53)

```python
        pending = {}
        for sock, (packet, _) in packets.items():
            pending[sock] = time.perf_counter()
            sock.sendall(packet)
        while pending:
            ready, _, _ = select.select(list(pending), [], [], 5)
            if not ready:
                raise TimeoutError(f"{kind}: {len(pending)} clients still waiting")
            for sock in ready:
                reply = json.loads(receive(sock))
                request = packets[sock][1]
                if game:
                    assert reply["type"] == "ok" and reply["id"] == request["id"]
                    room, seat = peers[sock]
                    room.check(event(sock, "game.state"), seat)
                else:
                    assert reply == request
                elapsed = time.perf_counter() - pending.pop(sock)
                if turn:
                    samples.append(1000 * elapsed)
        if turn >= rounds and time.perf_counter() - start >= seconds:
```

Mỗi vòng lưu thời điểm trước `sendall` của từng client, sau đó chờ các socket bằng `select.select` trong chương trình Python đo tải. Máy chủ vẫn dùng poll. Echo so toàn bộ thông điệp. Với state.get, phải đọc cả ok khớp id và trạng thái đúng người. Vòng làm nóng không được tính. [tests/test_load.py:54–95](../tests/test_load.py#L54-L95) tính phân vị trên danh sách đã sắp xếp và ghi CSV.

- **Throughput** là số lệnh đã kiểm tra chia thời gian đo. Với 231.792 lệnh trong 10,0019 giây, kết quả xấp xỉ 23.174,7 lệnh/giây. Một lệnh có thể sinh hai thông điệp phản hồi.
- **Latency** ở đây tính từ lúc client bắt đầu gửi đến khi đọc và kiểm tra xong. Ví dụ 100 mẫu đã sắp xếp, P95 là mẫu thứ 95 theo cách lấy hạng trong mã. P50 là trung vị theo hạng, P99 gần đuôi chậm. P95 không phải trung bình.
- [CSV thực tế](ket-qua-tai-10.3.csv) cho state.get ghi 66 kết nối, 6 phòng × (10 người + 1 quản trò), P95 2,102 ms. Bài echo 128 socket chỉ thử trả dữ liệu. Đó là hai khối lượng công việc khác nhau. 128 là số ô cấu hình, không phải kết quả đo số người chơi tối đa qua 4G.

**Tự kiểm chứng trong WSL 2.** Ở thư mục gốc chạy `make -j4 test-net test-ws`. Đọc từng tên PASS rồi đối chiếu [test_net.py](../tests/test_net.py) và [test_ws.py](../tests/test_ws.py). Chạy `make test-load` riêng để phép đo đỡ bị cạnh tranh tài nguyên. File mới ở `build/load.csv` có thể khác bảng tham chiếu. Tự giải thích vì sao độ trễ có cả chi phí phía client.

**Bài tập kết chương.** Đóng tài liệu, tự vẽ listener, hai socket đã kết nối và eventfd. Đặt câu hỏi “khi An chat, những fd nào cần đọc và ghi?”. Đáp án tối thiểu là đọc fd An, xếp ok và tin của An, xếp tin cho Bình cùng phòng, ghi lần lượt lên các fd thích hợp. Không cần listener nhận kết nối mới cho từng tin, cũng không cần worker tài khoản. Chuyển sang [luồng 11](02-luong-hoat-dong-24-chuc-nang.md#luong-11) để kiểm chứng.
