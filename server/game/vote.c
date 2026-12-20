#include "vote.h"
#include <string.h>

const char *vote_choose(Game *game, int64_t voter_id, int64_t target_id)
{
    int seat = game_seat(game, voter_id);
    if (game->phase != VOTE || game->vote_closed || seat < 0 || game->players[seat].death_round)
        return "FORBIDDEN";

    // Mỗi ghế chỉ giữ một phiếu. Mã 0 rút phiếu đã gửi.
    GamePlayer *voter = &game->players[seat];
    if (!target_id && voter->vote_id) {
        voter->vote_id = 0;
        return NULL;
    }
    int target = game_seat(game, target_id);
    if (target < 0 || target == seat || game->players[target].death_round)
        return "INVALID_TARGET";
    voter->vote_id = target_id;
    return NULL;
}

Ballot vote_snapshot(const Game *game)
{
    Ballot ballot = {.round = game->round, .skipped = game_skip_ready(game)};
    int alive = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (!p->id || p->death_round) {
            ballot.targets[i] = -1;
            continue;
        }
        alive++;
        int target = game_seat(game, p->vote_id);
        if (target >= 0 && target != i && !game->players[target].death_round)
            ballot.targets[i] = target + 1;
    }
    ballot.required = alive / 2 < 2 ? 2 : alive / 2;
    return ballot;
}

void vote_resolve(Game *game)
{
    if (game->phase != VOTE || game->vote_closed)
        return;
    game->vote_closed = true;
    Ballot ballot = vote_snapshot(game);
    memset(game->votes, 0, sizeof(game->votes));
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (ballot.targets[i] > 0)
            game->votes[ballot.targets[i] - 1]++;
        game->players[i].vote_id = 0;
    }

    // Tính ngưỡng trước khi đánh dấu người bị loại, kể cả ghế đang mất mạng.
    int highest = 0, leader = -1;
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (game->votes[i] > highest) {
            highest = game->votes[i];
            leader = i;
        } else if (game->votes[i] == highest) {
            leader = -1;
        }
    }
    if (!highest)
        ballot.status = "NO_VOTES";
    else if (leader < 0)
        ballot.status = "TIE";
    else if (highest < ballot.required)
        ballot.status = "INSUFFICIENT";
    else {
        ballot.status = "ELIMINATED";
        ballot.eliminated_seat = leader + 1;
        GamePlayer *p = &game->players[leader];
        game->eliminated_id = p->id;
        p->death_round = game->round;
    }
    if (game->history_count == MAX_BALLOTS) {
        memmove(game->history, game->history + 1, (MAX_BALLOTS - 1) * sizeof(Ballot));
        game->history_count--;
    }
    game->history[game->history_count++] = ballot;
}
