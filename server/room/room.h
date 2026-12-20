#ifndef ROOM_H
#define ROOM_H

#include "../net/connection.h"
#include "../game/game.h"
#include <jansson.h>

enum { CODE_LENGTH = 4, TICKET_BYTES = 32, RESUME_MS = 120000 };
typedef struct {
    char value[2 * TICKET_BYTES + 1];
    int64_t expires;
} Ticket;

typedef struct Room {
    char code[CODE_LENGTH + 1];
    Connection *host;
    Connection *players[ROOM_SEATS];
    GameSettings settings;
    Game game;
    // Vị trí cuối dành cho quản trò. Không đưa vé vào game.state.
    Ticket tickets[ROOM_SEATS + 1];
} Room;

void room_online(Connection *client);
void room_offline(Connection *client);
void room_refresh_lobby(void);
int room_tick(int64_t now, int max_wait);
void room_resume(Connection *client);
void room_revoke_ticket(Connection *client);
const char *room_restore(Connection *client, json_t *data, int64_t now);
const char *room_command(Connection *client, const char *id, const char *type, json_t *data);

// Các hàm gửi nhận quyền quản lý đối tượng data do bên gọi tạo.
void room_event(Connection *client, const char *type, json_t *data);
void room_ok(Connection *client, const char *id, json_t *data);
void room_broadcast(const Room *room, const char *type, json_t *data);
json_t *room_settings(const Room *room);

#endif
