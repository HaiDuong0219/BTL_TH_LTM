#include "game.h"
#include "night.h"
#include "vote.h"

#include <sodium.h>
#include <stdio.h>

// Đơn vị giây. Thời lượng thử nhanh chỉ do tiến trình server lựa chọn.
static const struct {
    const char *name;
    int seconds;
    int fast_seconds;
} phases[] = {
    [LOBBY]      = {"LOBBY",    0, 0},
    [NIGHT]      = {"NIGHT",   30, 5},
    [WITCH_TURN] = {"WITCH",   12, 2},
    [DAWN]       = {"DAWN",     4, 1},
    [DISCUSS]    = {"DISCUSS", 60, 6},
    [VOTE]       = {"VOTE",    30, 3},
    [RESOLVE]    = {"RESOLVE",  4, 1},
    [FINISHED]   = {"FINISHED", 15, 6}
};

int game_seat(const Game *game, int64_t id)
{
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (id > 0 && game->players[i].id == id)
            return i;
    }
    return -1;
}

Winner game_winner(const Game *game)
{
    int wolves = 0, village = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (!p->id || p->death_round)
            continue;
        if (p->role == WEREWOLF)
            wolves++;
        else
            village++;
    }
    if (!wolves)
        return village ? VILLAGE_WIN : DRAW;
    return wolves >= village ? WOLVES_WIN : ONGOING;
}

const char *game_phase_name(Phase phase)
{
    return phases[phase].name;
}

const char *game_role_name(Role role)
{
    static const char *names[] = {"VILLAGER", "WEREWOLF", "SEER", "WITCH", "GUARD"};
    return names[role];
}

GameSettings game_defaults(bool fast)
{
    GameSettings settings = {.reveal_on_death = true, .dead_chat = true, .allow_skip = true};
    for (Phase p = NIGHT; p <= FINISHED; p++)
        settings.seconds[p] = fast ? phases[p].fast_seconds : phases[p].seconds;
    return settings;
}

static int duration(const Game *game, Phase phase)
{
    int seconds = game->settings.seconds[phase];
    if (!seconds)
        seconds = game->fast ? phases[phase].fast_seconds : phases[phase].seconds;
    return 1000 * seconds;
}

int game_duration(const Game *game)
{
    return duration(game, game->phase);
}

bool game_start(Game *game, int64_t now, bool fast)
{
    if (game->phase != LOBBY || !game->host_id)
        return false;
    int count = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (game->players[i].id)
            count++;
    }
    if (count < MIN_PLAYERS)
        return false;

    // Các phần tử còn lại có giá trị 0, tức Dân Làng.
    Role deck[ROOM_SEATS] = {WEREWOLF, SEER, WITCH, GUARD};
    if (count >= 7)
        deck[4] = WEREWOLF;
    for (int i = count - 1; i > 0; i--) {
        int j = (int)randombytes_uniform((uint32_t)i + 1);
        Role temp = deck[i];
        deck[i] = deck[j];
        deck[j] = temp;
    }

    // Trộn vai, giữ nguyên số ghế kể cả khi có ghế trống ở giữa.
    int next = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (game->players[i].id)
            game->players[i].role = deck[next++];
    }
    snprintf(game->id, sizeof(game->id), "g%08x%08x", randombytes_random(), randombytes_random());
    game->phase = NIGHT;
    game->fast = fast;
    if (!game->settings.seconds[NIGHT])
        game->settings = game_defaults(fast);
    game->phase_id = 1;
    game->round = 1;
    game->deadline_ms = now + game_duration(game);
    return true;
}

int game_skip_required(const Game *game)
{
    int alive = 0;
    for (int i = 0; i < ROOM_SEATS; i++)
        if (game->players[i].id && !game->players[i].death_round)
            alive++;
    return (3 * alive + 3) / 4;
}

bool game_skip_ready(const Game *game)
{
    int count = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (p->id && !p->death_round && p->skip)
            count++;
    }
    return count && count >= game_skip_required(game);
}

bool game_advance(Game *game, int64_t now)
{
    if (game->phase == LOBBY || now < game->deadline_ms)
        return false;

    // Dùng hạn cũ để thời gian xử lý của poll không cộng dồn qua các pha.
    while (now >= game->deadline_ms) {
        if (game->phase == FINISHED) {
            *game = (Game){0};
            return true;
        }
        // Hiển thị bình minh hoặc tổng kết trước khi công bố vai.
        if (game->winner != ONGOING) {
            game->phase = FINISHED;
            game->phase_id++;
            game->deadline_ms = now + game_duration(game);
            return true;
        }
        if (game->phase == NIGHT) {
            night_lock(game);
        } else if (game->phase == WITCH_TURN) {
            night_resolve(game);
            game->winner = game_winner(game);
        } else if (game->phase == VOTE) {
            vote_resolve(game);
            game->winner = game_winner(game);
        }
        if (game->phase == RESOLVE) {
            for (int i = 0; i < ROOM_SEATS; i++)
                game->players[i].skip = false;
            game->vote_closed = false;
            game->eliminated_id = 0;
            // Chỉ bỏ qua vòng trống sau khi chốt mọi lựa chọn đang chờ.
            int cycle = 0;
            for (Phase p = NIGHT; p <= RESOLVE; p++)
                cycle += duration(game, p);
            int64_t skipped = (now - game->deadline_ms) / cycle;
            if (skipped) {
                game->last_guard_id = 0;
                game->round += skipped;
                game->phase_id += skipped * RESOLVE;
                game->deadline_ms += skipped * cycle;
            }
            game->round++;
            game->phase = NIGHT;
        } else {
            game->phase++;
        }
        game->phase_id++;
        game->deadline_ms += game_duration(game);
    }
    return true;
}
