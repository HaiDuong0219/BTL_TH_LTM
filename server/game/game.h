#ifndef GAME_H
#define GAME_H

#include "../auth/account.h"

enum { MIN_PLAYERS = 5, ROOM_SEATS = 10, MAX_CHECKS = 32, MAX_BALLOTS = 32 };
typedef enum { VILLAGER, WEREWOLF, SEER, WITCH, GUARD } Role;
typedef enum { LOBBY, NIGHT, WITCH_TURN, DAWN, DISCUSS, VOTE, RESOLVE, FINISHED } Phase;
typedef enum { ONGOING, VILLAGE_WIN, WOLVES_WIN, DRAW } Winner;
typedef enum { NO_ACTION, WOLF_PICK, SEER_CHECK, PROTECT, HEAL, POISON } Action;

typedef struct {
    bool reveal_on_death;
    bool dead_chat;
    bool allow_skip;
    int seconds[FINISHED + 1];
} GameSettings;

typedef struct {
    int64_t round;
    int required;
    // Theo thứ tự ghế: -1 không có quyền, 0 bỏ qua, 1..10 là ghế bị chọn.
    int targets[ROOM_SEATS];
    const char *status;
    int eliminated_seat;
    bool skipped;
} Ballot;

typedef struct {
    int64_t round;
    int64_t target_id;
    Role role;
} SeerCheck;

typedef struct {
    int64_t id;
    char name[NAME_MAX_LEN + 1];
    int avatar;
    Role role;
    int64_t death_round;
    int64_t vote_id;
    bool skip;
    Action action;
    int64_t target_id;
} GamePlayer;

typedef struct {
    char id[24];
    int64_t host_id;
    int host_avatar;
    char host_name[NAME_MAX_LEN + 1];
    GamePlayer players[ROOM_SEATS];
    Phase phase;
    int64_t phase_id;
    int64_t round;
    int64_t deadline_ms;
    int64_t empty_timeout_ms;
    Winner winner;
    int votes[ROOM_SEATS];
    int64_t eliminated_id;
    bool vote_closed;
    Ballot history[MAX_BALLOTS];
    int history_count;
    GameSettings settings;
    int64_t last_guard_id;
    int64_t victim_id;
    bool heal_used;
    bool poison_used;
    SeerCheck checks[MAX_CHECKS];
    int check_count;
    bool fast;
} Game;

bool game_start(Game *game, int64_t now, bool fast);
GameSettings game_defaults(bool fast);
int game_seat(const Game *game, int64_t id);
Winner game_winner(const Game *game);
bool game_advance(Game *game, int64_t now);
int game_skip_required(const Game *game);
bool game_skip_ready(const Game *game);
int game_duration(const Game *game);
const char *game_phase_name(Phase phase);
const char *game_role_name(Role role);

#endif
