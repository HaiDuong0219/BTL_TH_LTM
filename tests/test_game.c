#include "game/game.h"

#include <assert.h>
#include <sodium.h>
#include <stdio.h>
#include <string.h>

static Game setup(int count)
{
    Game game = {.host_id = 100};
    for (int i = 0; i < count; i++)
        game.players[(i * 3) % ROOM_SEATS].id = i + 1;
    return game;
}

static void test_deal(void)
{
    Game small = setup(4);
    assert(!game_start(&small, 0, false));
    for (int n = MIN_PLAYERS; n <= ROOM_SEATS; n++) {
        for (int repeat = 0; repeat < 50; repeat++) {
            Game game = setup(n);
            assert(game_start(&game, 0, false));
            assert(!game_start(&game, 500, true));
            int counts[5] = {0};
            for (int i = 0; i < n; i++) {
                GamePlayer p = game.players[(i * 3) % ROOM_SEATS];
                assert(p.id == i + 1);
                counts[p.role]++;
            }
            assert(counts[WEREWOLF] == (n < 7 ? 1 : 2));
            assert(counts[VILLAGER] == n - 3 - counts[WEREWOLF]);
            assert(counts[SEER] == 1 && counts[GUARD] == 1 && counts[WITCH] == 1);
        }
    }
    puts("PASS: role counts and stable seats for 5-10 players");
}

static void test_time(void)
{
    Game first = setup(5), second = setup(10);
    assert(game_start(&first, 1000, false));
    assert(game_start(&second, 15000, false));
    assert(strcmp(first.id, second.id));
    assert(first.deadline_ms == 31000 && second.deadline_ms == 45000);
    assert(!game_advance(&first, 30999));
    assert(game_advance(&first, 31000) && first.phase == WITCH_TURN);
    assert(!game_advance(&second, 31000) && second.phase == NIGHT);
    assert(game_advance(&first, 43999) && first.phase == DAWN);
    assert(first.deadline_ms == 47000);
    assert(game_advance(&first, 47000) && first.phase == DISCUSS);
    assert(game_advance(&first, 107000) && first.phase == VOTE);
    assert(game_advance(&first, 137000) && first.phase == RESOLVE);
    assert(game_advance(&first, 141000) && first.phase == NIGHT);
    assert(first.round == 2 && first.phase_id == 7);
    assert(game_advance(&first, 141000 + 140000 * 1000 + 47000));
    assert(first.round == 1002 && first.phase == DISCUSS && first.phase_id == 6010);
    puts("PASS: independent deadlines, phase boundaries and delayed poll");
}

static void test_settings(void)
{
    Game g = setup(6);
    g.settings = game_defaults(false);
    g.settings.seconds[NIGHT] = 15;
    g.settings.seconds[WITCH_TURN] = 20;
    g.settings.seconds[DISCUSS] = 90;
    g.settings.seconds[VOTE] = 45;
    assert(game_start(&g, 0, false) && g.deadline_ms == 15000);
    assert(game_advance(&g, 15000) && g.deadline_ms == 35000);
    assert(game_advance(&g, 39000) && g.deadline_ms == 129000);
    assert(game_advance(&g, 129000) && g.deadline_ms == 174000);
    assert(game_advance(&g, 178000 * 4) && g.round == 5 && g.phase == NIGHT);
    puts("PASS: custom room durations and multi-round clock catch-up");
}

int main(void)
{
    assert(sodium_init() >= 0);
    const int required[] = {3, 3, 4, 5, 6, 6, 7, 8};
    for (int alive = 3; alive <= 10; alive++) {
        Game g = setup(10);
        for (int i = alive; i < 10; i++) {
            g.players[i].death_round = 1;
            g.players[i].skip = true;
        }
        assert(game_skip_required(&g) == required[alive - 3]);
        for (int i = 0; i < alive; i++) {
            g.players[i].skip = true;
            assert(game_skip_ready(&g) == (i + 1 >= required[alive - 3]));
        }
    }
    puts("PASS: discussion threshold rounds up for 3-10 survivors, excludes dead seats");
    test_deal();
    test_time();
    test_settings();
    return 0;
}
