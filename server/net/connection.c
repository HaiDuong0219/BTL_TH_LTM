#define _POSIX_C_SOURCE 200809L
#include "connection.h"
#include "http.h"
#include "websocket.h"

#include <errno.h>
#include <poll.h>
#include <sodium.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>

int64_t connection_time_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

void connection_init(Connection *c, uint16_t port, bool echo)
{
    static uint64_t next_id;
    memset(c, 0, sizeof(*c));
    c->connection_id = ++next_id;
    c->state = echo ? TCP_ECHO : HTTP;
    c->port = port;
    c->deadline = connection_time_ms() + 5000;
}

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

static bool retry_later(void)
{
    return errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK;
}

// Dừng ngay khi có một phản hồi chờ ghi. Giữ phần chưa xử lý cho lượt sau.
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
}
