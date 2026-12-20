#ifndef NET_TLS_H
#define NET_TLS_H

#include <openssl/ssl.h>
#include <stdbool.h>

typedef struct {
    SSL *ssl;
    short want;
    int retry_bytes;
} TlsStream;

SSL_CTX *tls_context(const char *cert, const char *key);
bool tls_start(TlsStream *stream, SSL_CTX *ctx, int fd);
int tls_read(TlsStream *stream, void *buffer, int size);
int tls_write(TlsStream *stream, const void *buffer, int size);

#endif
