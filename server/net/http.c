#define _GNU_SOURCE
#include "http.h"
#include "websocket.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

typedef struct {
    const char *path;
    const char *mime;
    size_t size;
    unsigned char content[MAX_OUTPUT - 512];
} Asset;

static Asset assets[] = {
    {.path = "/index.html", .mime = "text/html"},
    {.path = "/test.html", .mime = "text/html"},
    {.path = "/css/auth.css", .mime = "text/css"},
    {.path = "/js/auth.js", .mime = "text/javascript"},
    {.path = "/css/room.css", .mime = "text/css"},
    {.path = "/js/room.js", .mime = "text/javascript"},
    {.path = "/css/game.css", .mime = "text/css"},
    {.path = "/js/game.js", .mime = "text/javascript"},
    {.path = "/js/interactions.js", .mime = "text/javascript"},
    {.path = "/js/scene.js", .mime = "text/javascript"},
    {.path = "/js/portraits.js", .mime = "text/javascript"},
    {.path = "/assets/moon-pack.svg", .mime = "image/svg+xml"},
    {.path = "/css/style.css", .mime = "text/css"},
    {.path = "/js/socket.js", .mime = "text/javascript"},
    {.path = "/assets/forest.svg", .mime = "image/svg+xml"}
};

bool http_load_assets(void)
{
    // Chỉ mở các tệp đã khai báo, trước khi vào vòng lặp poll.
    for (size_t i = 0; i < sizeof(assets) / sizeof(assets[0]); i++) {
        Asset *asset = &assets[i];
        char filename[128];
        snprintf(filename, sizeof(filename), "web%s", asset->path);
        FILE *file = fopen(filename, "rb");
        if (!file) {
            perror(filename);
            return false;
        }
        asset->size = fread(asset->content, 1, sizeof(asset->content), file);
        bool ok = !ferror(file) && feof(file);
        fclose(file);
        if (!ok) {
            fprintf(stderr, "Cannot read asset or file too large: %s\n", filename);
            return false;
        }
    }
    return true;
}

static void respond(Connection *c, const char *status, const Asset *asset)
{
    const char *extra = "";
    if (strncmp(status, "405", 3) == 0)
        extra = "Allow: GET\r\n";
    if (strncmp(status, "426", 3) == 0)
        extra = "Sec-WebSocket-Version: 13\r\nUpgrade: websocket\r\n";

    const void *body = asset ? (const void *)asset->content : (const void *)status;
    size_t length = asset ? asset->size : strlen(status);
    int n = snprintf((char *)c->buffer, 512,
                     "HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\n"
                     "Content-Length: %zu\r\nConnection: close\r\n"
                     "X-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\n%s\r\n",
                     status, asset ? asset->mime : "text/plain", length, extra);
    memcpy(c->buffer + n, body, length);
    c->length = (size_t)n + length;
    c->sent = 0;
    c->state = CLOSING;
    c->deadline = connection_time_ms() + 3000;
}

static char *trim(char *s)
{
    s += strspn(s, " \t");
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t'))
        s[--n] = '\0';
    return s;
}

static bool has_token(char *value, const char *token)
{
    char *part;
    while ((part = strsep(&value, ",")) != NULL) {
        if (strcasecmp(trim(part), token) == 0)
            return true;
    }
    return false;
}

typedef struct {
    char *host, *origin, *key, *version, *forwarded_proto;
    bool connection_upgrade, websocket;
} Headers;

static bool parse_headers(char *line, Headers *h)
{
    while (*line) {
        char *end = strstr(line, "\r\n");
        if (!end)
            return false;
        *end = '\0';
        char *value = strchr(line, ':');
        if (!value || value == line)
            return false;
        *value++ = '\0';
        if (strspn(line, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
                         "0123456789!#$%&'*+-.^_\x60|~") != strlen(line))
            return false;
        value = trim(value);
        char **field = NULL;
        if (!strcasecmp(line, "Host"))
            field = &h->host;
        else if (!strcasecmp(line, "Origin"))
            field = &h->origin;
        else if (!strcasecmp(line, "X-Forwarded-Proto"))
            field = &h->forwarded_proto;
        else if (!strcasecmp(line, "Sec-WebSocket-Key"))
            field = &h->key;
        else if (!strcasecmp(line, "Sec-WebSocket-Version"))
            field = &h->version;
        else if (!strcasecmp(line, "Connection"))
            h->connection_upgrade |= has_token(value, "Upgrade");
        else if (!strcasecmp(line, "Upgrade"))
            h->websocket |= has_token(value, "websocket");
        else if (!strcasecmp(line, "Transfer-Encoding") ||
                 (!strcasecmp(line, "Content-Length") && strcmp(value, "0")))
            return false;
        if (field) {
            if (*field)
                return false;
            *field = value;
        }
        line = end + 2;
    }
    return h->host && *h->host;
}

static bool matches_host(const char *host, const char *name, uint16_t port, uint16_t standard)
{
    char expected[264];
    snprintf(expected, sizeof(expected), "%s:%u", name, (unsigned)port);
    return !strcasecmp(host, expected) || (port == standard && !strcasecmp(host, name));
}

static bool allowed_host(const Connection *c, const Headers *h)
{
    if (c->public_host) {
        if (c->tls.ssl)
            return matches_host(h->host, c->public_host, c->port, 443);
        // Chỉ chế độ tunnel trên loopback nhận giao thức ngoài từ proxy.
        return h->forwarded_proto && !strcasecmp(h->forwarded_proto, "https") &&
               !strcasecmp(h->host, c->public_host);
    }
    // Portproxy chuyển TCP nguyên vẹn. Host là IP Windows mà người chơi đã mở.
    if (c->lan_ip)
        return matches_host(h->host, c->lan_ip, c->port, 80);
    return matches_host(h->host, "localhost", c->port, 80) ||
           matches_host(h->host, "127.0.0.1", c->port, 80);
}

static void route(Connection *c, char *request)
{
    char *end = strstr(request, "\r\n");
    if (!end)
        goto malformed;
    *end = '\0';
    char *method = strsep(&request, " ");
    char *path = strsep(&request, " ");
    Headers h = {0};
    if (!path || *path != '/' || !request || strcmp(request, "HTTP/1.1") ||
        !parse_headers(end + 2, &h))
        goto malformed;
    if (strcmp(method, "GET")) {
        respond(c, "405 Method Not Allowed", NULL);
        return;
    }
    if (!allowed_host(c, &h)) {
        respond(c, "403 Forbidden", NULL);
        return;
    }

    path[strcspn(path, "?")] = '\0';
    if (strcmp(path, "/ws") == 0) {
        if (!h.connection_upgrade || !h.websocket || !h.version || strcmp(h.version, "13")) {
            respond(c, "426 Upgrade Required", NULL);
            return;
        }
        char expected[272];
        snprintf(expected, sizeof(expected), "%s://%s", c->public_host ? "https" : "http", h.host);
        if ((!h.origin && (c->lan_ip || c->public_host)) ||
            (h.origin && strcasecmp(h.origin, expected))) {
            respond(c, "403 Forbidden", NULL);
            return;
        }
        if (!h.key || !ws_upgrade(c, h.key))
            goto malformed;
        return;
    }

    if (!strcmp(path, "/"))
        path = "/index.html";
    if (c->public_host && (!strcmp(path, "/test.html") || !strcmp(path, "/js/socket.js"))) {
        respond(c, "404 Not Found", NULL);
        return;
    }
    for (size_t i = 0; i < sizeof(assets) / sizeof(assets[0]); i++) {
        if (!strcmp(path, assets[i].path)) {
            respond(c, "200 OK", &assets[i]);
            return;
        }
    }
    respond(c, "404 Not Found", NULL);
    return;

malformed:
    respond(c, "400 Bad Request", NULL);
}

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
    memcpy(header, data, length - 2);
    header[length - 2] = '\0';
    route(c, header);
    return length;
}
