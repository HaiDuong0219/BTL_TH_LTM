#include "game/vote.h"
#include "game/night.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Game setup(int n, int wolves)
{
    Game g = {.phase = VOTE, .round = 1, .phase_id = 5, .deadline_ms = 1000, .host_id = 99};
    // Cố ý để trống ghế 01 và dùng ID khác số ghế.
    for (int i = 1; i <= n; i++) {
        g.players[i].id = 10 * i;
        g.players[i].role = i <= wolves ? WEREWOLF : VILLAGER;
    }
    return g;
}

static void rejected(Game *g, int voter, int target, const char *expected)
{
    const char *error = vote_choose(g, voter, target);
    assert(error && !strcmp(error, expected));
}

static void permissions(void)
{
    Game g = setup(5, 1);
    g.players[4].death_round = 1;
    rejected(&g, 99, 10, "FORBIDDEN");
    rejected(&g, 40, 10, "FORBIDDEN");
    rejected(&g, 20, 40, "INVALID_TARGET");
    rejected(&g, 20, 20, "INVALID_TARGET");
    rejected(&g, 20, 99, "INVALID_TARGET");
    rejected(&g, 20, -1, "INVALID_TARGET");
    assert(!vote_choose(&g, 20, 10));
    assert(!vote_choose(&g, 20, 30));
    rejected(&g, 20, 20, "INVALID_TARGET");
    assert(g.players[2].vote_id == 30);
    assert(!vote_choose(&g, 20, 0));
    assert(game_advance(&g, 1000) && g.phase == RESOLVE);
    assert(g.vote_closed && !g.eliminated_id && !g.votes[1] && !g.votes[3]);
    rejected(&g, 20, 10, "FORBIDDEN");
    puts("PASS: eligible voters, target validation, replacement, withdrawal and no votes");
}

static void tally(void)
{
    Game g = setup(7, 2);
    assert(!vote_choose(&g, 10, 20));
    assert(!vote_choose(&g, 20, 10));
    assert(!vote_choose(&g, 30, 20));
    assert(!vote_choose(&g, 40, 10));
    assert(!vote_choose(&g, 50, 60));
    assert(game_advance(&g, 1000));
    assert(!g.eliminated_id && g.votes[1] == 2 && g.votes[2] == 2 && g.votes[6] == 1);
    assert(game_advance(&g, 5000) && g.phase == NIGHT && !g.vote_closed);
    assert(game_advance(&g, 111000) && g.phase == VOTE && g.round == 2);
    assert(!vote_choose(&g, 10, 20));
    assert(!vote_choose(&g, 20, 10));
    assert(!vote_choose(&g, 30, 60));
    assert(!vote_choose(&g, 30, 60));
    assert(!vote_choose(&g, 40, 60));
    assert(!vote_choose(&g, 50, 60));
    assert(game_advance(&g, 141000) && g.eliminated_id == 60);
    assert(g.votes[6] == 3 && g.players[6].death_round == 2);
    assert(g.history_count == 2 && !strcmp(g.history[0].status, "TIE"));
    assert(g.history[1].required == 3 && g.history[1].targets[3] == 7);
    for (int i = 0; i < ROOM_SEATS; i++)
        assert(!g.players[i].vote_id);
    assert(game_advance(&g, 145000) && g.phase == NIGHT && !g.eliminated_id);
    assert(night_choose(&g, 10, "WOLF_PICK", 60));
    puts("PASS: top tie, new round, unique leader without majority and stable seats");
}

static void victory(void)
{
    Game g = setup(3, 1);
    assert(!vote_choose(&g, 20, 10));
    assert(!vote_choose(&g, 30, 10));
    assert(!game_advance(&g, 999));
    assert(game_advance(&g, 1000) && g.winner == VILLAGE_WIN && g.phase == RESOLVE);
    assert(game_advance(&g, 5000) && g.phase == FINISHED && g.phase_id == 7);
    assert(!game_advance(&g, 19999));
    assert(game_advance(&g, 20000) && g.phase == LOBBY && !g.host_id && !g.players[1].id);
    g = setup(5, 2);
    assert(!vote_choose(&g, 10, 50));
    assert(!vote_choose(&g, 20, 50));
    assert(game_advance(&g, 1000) && g.winner == WOLVES_WIN);
    assert(game_advance(&g, 5000) && g.phase == FINISHED);
    g.players[4].death_round = 1;
    assert(game_winner(&g) == WOLVES_WIN);
    for (int i = 1; i <= 5; i++)
        g.players[i].death_round = 1;
    assert(game_winner(&g) == DRAW);
    puts("PASS: village victory, wolf parity, numerical advantage, draw and reset");
}

static void dawn(void)
{
    Game g = setup(3, 1);
    g.phase = WITCH_TURN;
    g.players[2].role = WITCH;
    g.victim_id = 20;
    assert(!night_choose(&g, 20, "POISON", 10));
    assert(game_advance(&g, 1000) && g.phase == DAWN && g.winner == VILLAGE_WIN);
    assert(g.players[1].death_round && g.players[2].death_round);
    assert(game_advance(&g, 5000) && g.phase == FINISHED);
    g = setup(3, 1);
    g.phase = WITCH_TURN;
    g.victim_id = 30;
    assert(game_advance(&g, 1000) && g.phase == DAWN && g.winner == WOLVES_WIN);
    assert(game_advance(&g, 5000) && g.phase == FINISHED);
    puts("PASS: simultaneous night resolution precedes winner check, no extra discussion");
}

static void catchup(void)
{
    Game g = setup(5, 1);
    g.fast = true;
    assert(!vote_choose(&g, 20, 10));
    assert(!vote_choose(&g, 30, 10));
    assert(game_advance(&g, 1000000));
    assert(g.winner == VILLAGE_WIN && g.phase == FINISHED && g.round == 1);
    assert(g.deadline_ms == 1006000);
    assert(game_advance(&g, 1006000) && g.phase == LOBBY);
    puts("PASS: delayed poll cannot skip the final result or start another night");
}

static void thresholds(void)
{
    const int expected[] = {0, 0, 0, 2, 2, 2, 3, 3, 4, 4, 5};
    for (int n = 3; n <= ROOM_SEATS; n++) {
        Game g = {.phase = VOTE};
        for (int i = 0; i < n; i++)
            g.players[i].id = i + 1;
        assert(vote_snapshot(&g).required == expected[n]);
        for (int i = 1; i < expected[n]; i++)
            assert(!vote_choose(&g, i, n));
        Game short_vote = g;
        vote_resolve(&short_vote);
        assert(!short_vote.eliminated_id && !strcmp(short_vote.history[0].status, "INSUFFICIENT"));
        assert(!vote_choose(&g, expected[n], n));
        assert(!g.eliminated_id);
        vote_resolve(&g);
        assert(g.eliminated_id == n && g.history[0].required == expected[n]);
    }
    Game g = setup(4, 1);
    for (int i = 1; i <= MAX_BALLOTS + 2; i++) {
        g.round = i;
        g.vote_closed = false;
        assert(!vote_choose(&g, 10, 30) && !vote_choose(&g, 20, 30));
        assert(!vote_choose(&g, 30, 10) && !vote_choose(&g, 40, 10));
        vote_resolve(&g);
        assert(!g.eliminated_id);
    }
    assert(g.history_count == MAX_BALLOTS && g.history[0].round == 3);
    puts("PASS: thresholds for 3-10 living seats, ties at threshold and bounded history");
}

int main(void)
{
    thresholds();
    permissions();
    tally();
    victory();
    dawn();
    catchup();
    return 0;
}
