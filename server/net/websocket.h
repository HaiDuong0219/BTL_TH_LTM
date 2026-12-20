#ifndef NET_WEBSOCKET_H
#define NET_WEBSOCKET_H

#include "connection.h"

enum { WS_CONT = 0, WS_TEXT = 1, WS_BINARY = 2, WS_CLOSE = 8, WS_PING = 9, WS_PONG = 10 };

bool ws_upgrade(Connection *c, const char *key);
void ws_frame(Connection *c, unsigned opcode, const void *payload, size_t length);
size_t ws_receive(Connection *c, unsigned char *frame, size_t size);

#endif
