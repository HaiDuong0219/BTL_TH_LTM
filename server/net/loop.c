#define _GNU_SOURCE
#include "loop.h"
#include "connection.h"
#include "http.h"
#include "websocket.h"
#include "../auth/worker.h"
#include "../protocol/command.h"
#include "../room/room.h"

#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <unistd.h>

enum { LAN_FD = MAX_CLIENTS + 1, AUTH_FD, ACCEPT_BUDGET = 16, POLL_TIMEOUT_MS = 500 };

// Listener cục bộ ở vị trí 0, hai vị trí cuối cho LAN và eventfd.
static struct pollfd sockets[AUTH_FD + 1];
static Connection clients[MAX_CLIENTS + 1];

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
        if (listener == sockets[LAN_FD].fd)
            c->lan_ip = config->lan_ip;
        c->public_host = config->public_host;
        if (config->tls && !tls_start(&c->tls, config->tls, fd)) {
            close(fd);
            continue;
        }
        sockets[slot] = (struct pollfd){.fd = fd, .events = POLLIN};
    }
    return true;
}

static void process_clients(void)
{
    int64_t now = connection_time_ms();
    for (int i = 1; i <= MAX_CLIENTS; i++) {
        struct pollfd *socket_info = &sockets[i];
        if (socket_info->fd < 0)
            continue;

        if (connection_pending(&clients[i]))
            socket_info->revents |= POLLIN;
        if (!connection_tick(&clients[i], now) ||
            (socket_info->revents && !connection_process(&clients[i], socket_info->fd, socket_info->revents))) {
            room_offline(&clients[i]);
            SSL_free(clients[i].tls.ssl);
            close(socket_info->fd);
            socket_info->fd = -1;
            memset(&clients[i], 0, sizeof(clients[i]));
        }
    }
}

static void revoke_old_session(int64_t user_id)
{
    for (int i = 1; i <= MAX_CLIENTS; i++) {
        Connection *c = &clients[i];
        if (sockets[i].fd < 0 || c->state != WEBSOCKET || c->user_id != user_id)
            continue;
        room_revoke_ticket(c);
        room_offline(c);
        c->user_id = 0;
        c->username[0] = '\0';
        // Mã đóng riêng 4001 báo tài khoản đã đăng nhập ở kết nối khác.
        const unsigned char code[] = {0x0f, 0xa1};
        ws_frame(c, WS_CLOSE, code, sizeof(code));
    }
}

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
}

int server_run(uint16_t port, const ServerConfig *config,
               const volatile sig_atomic_t *stop_requested)
{
    bool echo = config->echo;
    const char *lan_ip = config->lan_ip, *bind_ip = config->bind_ip;
    if (!echo && !http_load_assets())
        return EXIT_FAILURE;
    umask(0077);
    int auth_fd = echo ? -1 : worker_start();
    if (!echo && auth_fd < 0) {
        fprintf(stderr, "Cannot start account worker\n");
        return EXIT_FAILURE;
    }
    sockets[AUTH_FD] = (struct pollfd){.fd = auth_fd, .events = POLLIN};
    int listener = open_listener("127.0.0.1", &port);
    int lan = bind_ip && listener >= 0 ? open_listener(bind_ip, &port) : -1;
    if (listener < 0 || (bind_ip && lan < 0)) {
        if (listener >= 0)
            close(listener);
        if (!echo)
            worker_stop();
        return EXIT_FAILURE;
    }

    sockets[0] = (struct pollfd){.fd = listener, .events = POLLIN};
    sockets[LAN_FD] = (struct pollfd){.fd = lan, .events = POLLIN};
    printf("Listening on 127.0.0.1:%u\n", (unsigned)port);
    if (config->public_host) {
        printf("%s URL: https://%s", config->tls ? "TLS" : "Tunnel", config->public_host);
        if (config->tls && port != 443)
            printf(":%u", (unsigned)port);
        puts("/");
    }
    if (lan_ip)
        printf("LAN URL: http://%s:%u/ (bind %s:%u)\n", lan_ip, (unsigned)port,
               bind_ip, (unsigned)port);
    fflush(stdout);
    for (int i = 1; i <= MAX_CLIENTS; i++)
        sockets[i].fd = -1;

    int status = EXIT_SUCCESS;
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
            break;
        }
    }

    for (int i = 0; i <= LAN_FD; i++) {
        if (i > 0 && i <= MAX_CLIENTS)
            SSL_free(clients[i].tls.ssl);
        if (sockets[i].fd >= 0)
            close(sockets[i].fd);
    }
    if (!echo)
        worker_stop();
    return status;
}
