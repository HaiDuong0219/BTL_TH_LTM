#include "websocket.h"
#include "../protocol/command.h"

#include <openssl/evp.h>
#include <sodium.h>
#include <stdio.h>
#include <string.h>

bool ws_upgrade(Connection *c, const char *key)
{
    // Khóa là 16 byte được mã hóa Base64. Băm chuỗi gốc theo RFC 6455.
    unsigned char decoded[18], encoded[25];
    if (strlen(key) != 24 || EVP_DecodeBlock(decoded, (const unsigned char *)key, 24) != 18)
        return false;
    EVP_EncodeBlock(encoded, decoded, 16);
    if (memcmp(encoded, key, 24))
        return false;

    char source[61];
    snprintf(source, sizeof(source), "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key);
    unsigned char digest[EVP_MAX_MD_SIZE], accept[29];
    unsigned int length;
    if (!EVP_Digest(source, strlen(source), digest, &length, EVP_sha1(), NULL) || length != 20)
        return false;
    EVP_EncodeBlock(accept, digest, 20);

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
}

void ws_frame(Connection *c, unsigned opcode, const void *payload, size_t length)
{
    // Server gửi frame không mask. Payload trong bản này tối đa 16 KiB.
    // Tận dụng lại phần đã gửi khi nhiều sự kiện phòng nối tiếp nhau.
    if (c->sent == c->length)
        c->sent = c->length = 0;
    if (c->sent && c->length + length + 4 > sizeof(c->buffer)) {
        c->length -= c->sent;
        memmove(c->buffer, c->buffer + c->sent, c->length);
        c->sent = 0;
    }
    size_t n = c->length;
    if (length > MAX_MESSAGE || n + 4 + length > sizeof(c->buffer)) {
        c->state = CLOSING;
        c->deadline = connection_time_ms();
        return;
    }
    c->buffer[n++] = (unsigned char)(0x80 | opcode);
    if (length < 126) {
        c->buffer[n++] = (unsigned char)length;
    } else {
        c->buffer[n++] = 126;
        c->buffer[n++] = (unsigned char)(length >> 8);
        c->buffer[n++] = (unsigned char)length;
    }
    if (length)
        memcpy(c->buffer + n, payload, length);
    c->length = n + length;
    if (opcode == WS_CLOSE) {
        c->state = CLOSING;
        c->deadline = connection_time_ms() + 3000;
    }
}

static size_t fail(Connection *c, unsigned code)
{
    unsigned char payload[2] = {(unsigned char)(code >> 8), (unsigned char)code};
    ws_frame(c, WS_CLOSE, payload, 2);
    return 0;
}

static bool utf8_valid(const unsigned char *text, size_t n)
{
    size_t i = 0;
    while (i < n) {
        unsigned char first = text[i++];
        if (first < 0x80)
            continue;
        if (first < 0xc2 || first > 0xf4)
            return false;
        size_t extra = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        if (n - i < extra)
            return false;
        // Loại mã quá dài, vùng surrogate và giá trị ngoài U+10FFFF.
        if ((first == 0xe0 && text[i] < 0xa0) || (first == 0xed && text[i] >= 0xa0) ||
            (first == 0xf0 && text[i] < 0x90) || (first == 0xf4 && text[i] > 0x8f))
            return false;
        for (size_t j = 0; j < extra; j++) {
            if ((text[i++] & 0xc0) != 0x80)
                return false;
        }
    }
    return true;
}

static void control(Connection *c, unsigned opcode, unsigned char *payload, size_t n)
{
    if (opcode == WS_PING) {
        ws_frame(c, WS_PONG, payload, n);
    } else if (opcode == WS_PONG) {
        if (!n && c->awaiting_pong) {
            c->awaiting_pong = false;
            c->deadline = connection_time_ms() + 30000;
        }
    } else {
        if (n == 1) {
            fail(c, 1002);
            return;
        }
        if (n >= 2) {
            unsigned code = (unsigned)payload[0] * 256 + payload[1];
            if (code < 1000 || (code >= 1004 && code <= 1006) ||
                (code > 1014 && code < 3000) || code > 4999) {
                fail(c, 1002);
                return;
            }
            if (!utf8_valid(payload + 2, n - 2)) {
                fail(c, 1007);
                return;
            }
        }
        ws_frame(c, WS_CLOSE, payload, n);
    }
}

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

    size_t offset = 2;
    uint64_t length = length_tag;
    if (length_tag >= 126) {
        size_t extra = length_tag == 126 ? 2 : 8;
        if (size < offset + extra)
            return 0;
        length = 0;
        for (size_t i = 0; i < extra; i++)
            length = (length << 8) | frame[offset++];
        if (length < 126 || (extra == 8 && (length < 65536 || frame[2] & 0x80)))
            return fail(c, 1002);
    }
    if (opcode < WS_CLOSE && length > MAX_MESSAGE - c->message_size)
        return fail(c, 1009);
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
}
