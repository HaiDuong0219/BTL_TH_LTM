#include "tls.h"

#include <openssl/err.h>
#include <poll.h>

// Khóa chỉ được đọc ở bước khởi động. Không chờ nhập mật khẩu trong terminal.
static int no_password(char *buf, int size, int writing, void *ctx)
{
    (void)buf;
    (void)size;
    (void)writing;
    (void)ctx;
    return 0;
}

SSL_CTX *tls_context(const char *cert, const char *key)
{
    SSL_CTX *ctx = SSL_CTX_new(TLS_server_method());
    if (!ctx)
        return NULL;
    SSL_CTX_set_default_passwd_cb(ctx, no_password);
    if (!SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION) ||
        !SSL_CTX_use_certificate_chain_file(ctx, cert) ||
        !SSL_CTX_use_PrivateKey_file(ctx, key, SSL_FILETYPE_PEM) ||
        !SSL_CTX_check_private_key(ctx)) {
        ERR_print_errors_fp(stderr);
        SSL_CTX_free(ctx);
        return NULL;
    }
    SSL_CTX_set_options(ctx, SSL_OP_NO_RENEGOTIATION);
    SSL_CTX_set_mode(ctx, SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
    return ctx;
}

bool tls_start(TlsStream *stream, SSL_CTX *ctx, int fd)
{
    stream->ssl = SSL_new(ctx);
    if (!stream->ssl || !SSL_set_fd(stream->ssl, fd)) {
        SSL_free(stream->ssl);
        stream->ssl = NULL;
        return false;
    }
    // SSL_read sẽ tiến hành bắt tay trên chính socket non-blocking.
    SSL_set_accept_state(stream->ssl);
    return true;
}

// >0 là số byte, -1 là chờ poll, 0 là đóng kết nối hoặc lỗi TLS.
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

int tls_write(TlsStream *stream, const void *buffer, int size)
{
    // Khi thử lại, giữ nguyên phần dữ liệu cũ dù phòng đã nối thêm frame.
    if (stream->retry_bytes)
        size = stream->retry_bytes;
    ERR_clear_error();
    int n = result(stream, SSL_write(stream->ssl, buffer, size));
    stream->retry_bytes = n < 0 ? size : 0;
    return n;
}
