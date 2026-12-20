#ifndef GAME_NIGHT_H
#define GAME_NIGHT_H

#include "game.h"

const char *night_action_name(Action action);
bool night_allowed(const Game *game, const GamePlayer *player, Action action);
const char *night_choose(Game *game, int64_t actor_id, const char *name, int64_t target_id);
void night_lock(Game *game);
void night_resolve(Game *game);

#endif
