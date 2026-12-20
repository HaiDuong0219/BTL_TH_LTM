#include "game/night.h"
#include <sodium.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Dùng vai cố định để tái hiện xung đột mà không sửa cách phân vai của server.
static Game setup(void)
{
    Game g = {.phase = NIGHT, .round = 1, .phase_id = 1, .host_id = 99, .deadline_ms = 30000};
    Role roles[] = {WEREWOLF, WEREWOLF, SEER, GUARD, WITCH, VILLAGER, VILLAGER};
    for (int i = 0; i < 7; i++) {
        g.players[i].id = i + 1;
        g.players[i].role = roles[i];
    }
    return g;
}

static void invalid(Game *g, int user, const char *name, int target, const char *error)
{
    const char *result = night_choose(g, user, name, target);
    assert(result && !strcmp(result, error));
}

static void test_choices(void)
{
    Game g = setup();
    invalid(&g, 99, "WOLF_PICK", 6, "FORBIDDEN");
    invalid(&g, 6, "SEER_CHECK", 1, "FORBIDDEN");
    invalid(&g, 5, "HEAL", 5, "FORBIDDEN");
    invalid(&g, 1, "WOLF_PICK", 2, "INVALID_TARGET");
    invalid(&g, 1, "WOLF_PICK", 99, "INVALID_TARGET");
    invalid(&g, 3, "SEER_CHECK", 3, "INVALID_TARGET");
    assert(!night_choose(&g, 1, "WOLF_PICK", 6));
    assert(!night_choose(&g, 1, "WOLF_PICK", 7));
    invalid(&g, 1, "WOLF_PICK", 1, "INVALID_TARGET");
    assert(g.players[0].target_id == 7);
    assert(!night_choose(&g, 2, "WOLF_PICK", 6));
    assert(!night_choose(&g, 3, "SEER_CHECK", 1));
    assert(!night_choose(&g, 3, "CANCEL", 0));
    assert(game_advance(&g, 30000));
    int victim = g.victim_id;
    assert((victim == 6 || victim == 7) && !g.check_count);
    invalid(&g, 5, "HEAL", victim == 6 ? 7 : 6, "INVALID_TARGET");
    assert(!night_choose(&g, 5, "HEAL", victim));
    assert(game_advance(&g, 42000) && g.heal_used);
    assert(!g.players[5].death_round && !g.players[6].death_round);

    g = setup();
    assert(!night_choose(&g, 1, "WOLF_PICK", 6));
    assert(!night_choose(&g, 1, "CANCEL", 0));
    assert(game_advance(&g, 30000) && !g.victim_id);
    puts("PASS: role permissions, changes, healing the chosen target and no wolf votes");
}

static void test_guard(void)
{
    // Một trong hai mục tiêu được bảo vệ. Kết quả phải là chặn được hoặc cắn ghế 7.
    int blocked = 0;
    for (int i = 0; i < 256; i++) {
        Game tie = setup();
        assert(!night_choose(&tie, 1, "WOLF_PICK", 6));
        assert(!night_choose(&tie, 2, "WOLF_PICK", 7));
        assert(!night_choose(&tie, 4, "GUARD", 6));
        assert(game_advance(&tie, 30000));
        assert(tie.victim_id == 0 || tie.victim_id == 7);
        blocked += tie.victim_id == 0;
        assert(game_advance(&tie, 42000) && !tie.players[5].death_round);
    }
    assert(blocked > 0 && blocked < 256);
    Game g = setup();
    assert(!night_choose(&g, 1, "WOLF_PICK", 4));
    assert(!night_choose(&g, 4, "GUARD", 4));
    assert(game_advance(&g, 30000) && !g.victim_id);
    assert(game_advance(&g, 140000) && !g.players[3].death_round);
    invalid(&g, 4, "GUARD", 4, "INVALID_TARGET");
    assert(game_advance(&g, 280000) && !g.last_guard_id);
    assert(!night_choose(&g, 4, "GUARD", 4));
    assert(game_advance(&g, 310000));
    assert(!night_choose(&g, 5, "POISON", 4));
    assert(game_advance(&g, 322000) && g.players[3].death_round == 3);
    puts("PASS: self-protection, consecutive restriction, skipped turn and poison bypass");
}

static void test_potions(void)
{
    Game g = setup();
    assert(!night_choose(&g, 2, "WOLF_PICK", 5));
    assert(game_advance(&g, 30000) && g.victim_id == 5);
    invalid(&g, 5, "HEAL", 4, "INVALID_TARGET");
    invalid(&g, 5, "POISON", 5, "INVALID_TARGET");
    assert(!night_choose(&g, 5, "POISON", 2));
    assert(!night_choose(&g, 5, "HEAL", 5));
    assert(!g.heal_used && !g.poison_used);
    assert(game_advance(&g, 42000) && g.heal_used && !g.poison_used);
    assert(!g.players[4].death_round && !g.players[1].death_round);
    assert(game_advance(&g, 140000));
    assert(!night_choose(&g, 2, "WOLF_PICK", 6));
    assert(game_advance(&g, 170000) && g.victim_id == 6);
    invalid(&g, 5, "HEAL", 6, "FORBIDDEN");
    assert(!night_choose(&g, 5, "POISON", 6));
    assert(game_advance(&g, 182000) && g.poison_used && g.players[5].death_round == 2);
    assert(game_advance(&g, 310000));
    invalid(&g, 5, "POISON", 1, "FORBIDDEN");
    puts("PASS: potion replacement, self-heal, spent potions and duplicate victim");
}

static void test_simultaneous(void)
{
    Game g = setup();
    assert(!night_choose(&g, 1, "WOLF_PICK", 5));
    assert(!night_choose(&g, 3, "SEER_CHECK", 1));
    assert(game_advance(&g, 30000));
    assert(g.check_count == 1 && g.checks[0].role == WEREWOLF);
    assert(!night_choose(&g, 5, "POISON", 1));
    assert(game_advance(&g, 42000));
    assert(g.players[0].death_round == 1 && g.players[4].death_round == 1);
    assert(game_advance(&g, 140000));
    invalid(&g, 1, "WOLF_PICK", 7, "FORBIDDEN");
    invalid(&g, 2, "WOLF_PICK", 5, "INVALID_TARGET");
    invalid(&g, 3, "SEER_CHECK", 1, "INVALID_TARGET");
    assert(game_advance(&g, 170000));
    invalid(&g, 5, "HEAL", 6, "FORBIDDEN");
    puts("PASS: simultaneous bite and poison, dead actors and targets");
}

static void test_catchup(void)
{
    Game g = setup();
    assert(!night_choose(&g, 1, "WOLF_PICK", 3));
    assert(!night_choose(&g, 3, "SEER_CHECK", 5));
    assert(!night_choose(&g, 4, "GUARD", 7));
    assert(game_advance(&g, 1400000));
    assert(g.round == 11 && !g.last_guard_id && g.players[2].death_round == 1);
    assert(g.check_count == 1 && g.checks[0].round == 1 && g.checks[0].role == WITCH);
    g = setup();
    for (int i = 1; i <= MAX_CHECKS + 1; i++) {
        assert(!night_choose(&g, 3, "SEER_CHECK", 4));
        assert(game_advance(&g, 140000 * i));
    }
    assert(g.check_count == MAX_CHECKS && g.checks[0].round == 2);
    assert(g.checks[MAX_CHECKS - 1].round == MAX_CHECKS + 1);
    puts("PASS: delayed poll preserves choices and bounded check history");
}

int main(void)
{
    assert(sodium_init() >= 0);
    test_choices();
    test_guard();
    test_potions();
    test_simultaneous();
    test_catchup();
    return 0;
}
