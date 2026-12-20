#ifndef NET_CONNECTION_H
#define NET_CONNECTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "../auth/account.h"
#include "tls.h"

enum { MAX_CLIENTS = 128, MAX_MESSAGE = 16384, MAX_HEADER = 8192, MAX_OUTPUT = 32768 };
typedef enum { TCP_ECHO, HTTP, WEBSOCKET, CLOSING } State;

typedef struct {
    State state;
    uint16_t port;
    const char *lan_ip;
    const char *public_host;
    TlsStream tls;
    int64_t deadline;
    bool awaiting_pong;
    uint64_t connection_id;
    int64_t user_id;
    int avatar;
    char username[NAME_MAX_LEN + 1];
    char pending_id[REQUEST_ID_LEN + 1];
    int64_t auth_window;
    unsigned auth_count;
    struct Room *room;
    bool watching_lobby;
    int64_t chat_window;
    unsigned chat_count;

    unsigned char input[MAX_MESSAGE + 14];
    size_t used;
    unsigned char buffer[MAX_OUTPUT];
    size_t length;
    size_t sent;

    // Một thông điệp WebSocket có thể trải trên nhiều frame.
    unsigned char message[MAX_MESSAGE];
    size_t message_size;
    bool fragmented;
} Connection;

int64_t connection_time_ms(void);
void connection_init(Connection *client, uint16_t port, bool echo);
bool connection_tick(Connection *client, int64_t now);
short connection_events(const Connection *client);
bool connection_pending(const Connection *client);
bool connection_process(Connection *client, int fd, short events);

#endif
