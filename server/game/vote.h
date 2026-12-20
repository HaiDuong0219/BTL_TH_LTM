#ifndef GAME_VOTE_H
#define GAME_VOTE_H

#include "game.h"

const char *vote_choose(Game *game, int64_t voter_id, int64_t target_id);
void vote_resolve(Game *game);
Ballot vote_snapshot(const Game *game);

#endif
