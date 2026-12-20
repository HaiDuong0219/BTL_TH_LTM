#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

// Chỉ liên kết với bản demo. Giả lập lỗi ghi sau khi trình duyệt nhận vé.
ssize_t __real_send(int fd, const void *data, size_t size, int flags);

ssize_t __wrap_send(int fd, const void *data, size_t size, int flags)
{
    static int selected = -1;
    const char ticket[] = "\"ticket\":\"";
    const char state[] = "\"type\":\"game.state\"";
    if (selected == -1 && memmem(data, size, ticket, sizeof(ticket) - 1)) {
        selected = fd;
    } else if (fd == selected && memmem(data, size, state, sizeof(state) - 1)) {
        selected = -2;
        fprintf(stderr, "DEMO: simulated one disconnected WebSocket (EPIPE)\n");
        errno = EPIPE;
        return -1;
    }
    return __real_send(fd, data, size, flags);
}
