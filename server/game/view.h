#ifndef GAME_VIEW_H
#define GAME_VIEW_H

#include "../room/room.h"

void game_send_state(const Room *room, Connection *viewer, int64_t now);
void game_publish(const Room *room, int64_t now);
void game_publish_votes(const Room *room);
void game_publish_skips(const Room *room);

#endif
