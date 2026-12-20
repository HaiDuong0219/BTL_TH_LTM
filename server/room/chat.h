#ifndef ROOM_CHAT_H
#define ROOM_CHAT_H

#include "room.h"

const char *chat_send(Connection *client, const char *id, json_t *data, bool dead);

#endif
