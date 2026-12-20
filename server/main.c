#define _POSIX_C_SOURCE 200809L
#include "net/loop.h"
#include "net/tls.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static volatile sig_atomic_t stop_requested;

static void request_stop(int signal_number)
{
    (void)signal_number;
    stop_requested = 1;
}

static bool private_ipv4(const char *text)
{
    struct in_addr address;
    if (inet_pton(AF_INET, text, &address) != 1)
        return false;
    uint32_t ip = ntohl(address.s_addr);
    return (ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8;
}

static bool valid_host(const char *host)
{
    if (strlen(host) > 253)
        return false;
    size_t label = 0;
    for (const char *p = host; *p; p++) {
        if (*p == '.') {
            if (!label || p[-1] == '-')
                return false;
            label = 0;
        } else {
            if ((!isalnum((unsigned char)*p) && (*p != '-' || !label)) || ++label > 63)
                return false;
        }
    }
    return label && host[strlen(host) - 1] != '-';
}

int main(int argc, char **argv)
{
    long port = 8080;
    bool echo = argc > 1 && strcmp(argv[1], "--echo") == 0;
    bool lan = argc > 1 && strcmp(argv[1], "--lan") == 0;
    bool tunnel = argc > 1 && !strcmp(argv[1], "--tunnel");
    bool tls = argc > 1 && !strcmp(argv[1], "--tls");
    int index = tls ? 5 : tunnel ? 3 : lan ? 4 : echo ? 2 : 1;
    if (argc < index || argc > index + 1) {
        fprintf(stderr, "Usage: %s [--echo | --lan LAN_IP BIND_IP | --tunnel HOST | "
                        "--tls HOST CERT KEY] [port]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if ((tunnel || tls) && !valid_host(argv[2])) {
        fprintf(stderr, "Invalid HOST: use a hostname without scheme, port or path\n");
        return EXIT_FAILURE;
    }
    // 127.0.0.2 cho phép thử đường LAN hoàn toàn trong máy.
    if (lan && (!private_ipv4(argv[2]) ||
                (!private_ipv4(argv[3]) && strcmp(argv[3], "127.0.0.2")))) {
        fprintf(stderr, "LAN_IP and BIND_IP must be private IPv4 addresses\n");
        return EXIT_FAILURE;
    }
    if (argc > index) {
        char *end;
        port = strtol(argv[index], &end, 10);
        if (argv[index][0] < '0' || argv[index][0] > '9' || *end != '\0' || port > 65535) {
            fprintf(stderr, "Port must be an integer in 0..65535\n");
            return EXIT_FAILURE;
        }
    }

    struct sigaction action = {.sa_handler = request_stop};
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) < 0 || sigaction(SIGTERM, &action, NULL) < 0) {
        perror("sigaction");
        return EXIT_FAILURE;
    }
    ServerConfig config = {
        .echo = echo, .lan_ip = lan ? argv[2] : NULL, .bind_ip = lan ? argv[3] : NULL,
        .public_host = (tunnel || tls) ? argv[2] : NULL
    };
    // Mặc định tách phiên Internet khỏi tài khoản localhost/LAN trên ổ đĩa.
    const char *db = getenv("MASOI_DB");
    if (config.public_host && (!db || !*db) && setenv("MASOI_DB", ":memory:", 1) < 0) {
        perror("MASOI_DB");
        return EXIT_FAILURE;
    }
    if (tls) {
        // OpenSSL ghi lên socket mà không dùng MSG_NOSIGNAL.
        if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
            return EXIT_FAILURE;
        config.tls = tls_context(argv[3], argv[4]);
        if (!config.tls)
            return EXIT_FAILURE;
    }
    int status = server_run((uint16_t)port, &config, &stop_requested);
    SSL_CTX_free(config.tls);
    return status;
}
