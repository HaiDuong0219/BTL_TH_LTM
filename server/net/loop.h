#ifndef NET_LOOP_H
#define NET_LOOP_H

#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <openssl/types.h>

typedef struct {
    bool echo;
    const char *lan_ip, *bind_ip;
    const char *public_host;
    SSL_CTX *tls;
} ServerConfig;

int server_run(uint16_t port, const ServerConfig *config,
               const volatile sig_atomic_t *stop_requested);

#endif
