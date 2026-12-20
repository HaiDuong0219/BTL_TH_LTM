#include "night.h"
#include <sodium.h>
#include <string.h>

const char *night_action_name(Action action)
{
    static const char *names[] = {"", "WOLF_PICK", "SEER_CHECK", "GUARD", "HEAL", "POISON"};
    return names[action];
}

bool night_allowed(const Game *game, const GamePlayer *player, Action action)
{
    if (!player->id || player->death_round)
        return false;
    if (game->phase == NIGHT) {
        return (action == WOLF_PICK && player->role == WEREWOLF) ||
               (action == SEER_CHECK && player->role == SEER) ||
               (action == PROTECT && player->role == GUARD);
    }
    if (game->phase == WITCH_TURN && player->role == WITCH) {
        return (action == HEAL && !game->heal_used && game->victim_id) ||
               (action == POISON && !game->poison_used);
    }
    return false;
}

const char *night_choose(Game *game, int64_t actor_id, const char *name, int64_t target_id)
{
    int seat = game_seat(game, actor_id);
    if (seat < 0 || game->players[seat].death_round)
        return "FORBIDDEN";
    GamePlayer *actor = &game->players[seat];
    if (!strcmp(name, "CANCEL") && !target_id && actor->action != NO_ACTION) {
        actor->action = NO_ACTION;
        actor->target_id = 0;
        return NULL;
    }
    Action action = WOLF_PICK;
    while (action <= POISON && strcmp(name, night_action_name(action)))
        action++;
    if (action > POISON || !night_allowed(game, actor, action))
        return "FORBIDDEN";

    int index = game_seat(game, target_id);
    if (index < 0 || game->players[index].death_round)
        return "INVALID_TARGET";
    if ((action == WOLF_PICK && game->players[index].role == WEREWOLF) ||
        ((action == SEER_CHECK || action == POISON) && actor_id == target_id) ||
        (action == PROTECT && target_id == game->last_guard_id) ||
        (action == HEAL && target_id != game->victim_id))
        return "INVALID_TARGET";

    // Một ô lựa chọn mỗi người, kể cả khi Phù Thủy đổi loại bình.
    actor->action = action;
    actor->target_id = target_id;
    return NULL;
}

static void record_check(Game *game, const GamePlayer *target)
{
    // Giới hạn lịch sử vì ván thử có thể kéo dài vô hạn.
    if (game->check_count == MAX_CHECKS) {
        memmove(game->checks, game->checks + 1, (MAX_CHECKS - 1) * sizeof(SeerCheck));
        game->check_count--;
    }
    game->checks[game->check_count++] = (SeerCheck){game->round, target->id, target->role};
}

void night_lock(Game *game)
{
    int votes[ROOM_SEATS] = {0};
    game->last_guard_id = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        GamePlayer *p = &game->players[i];
        if (p->action == NO_ACTION)
            continue;
        int target = game_seat(game, p->target_id);
        if (target >= 0) {
            if (p->action == WOLF_PICK)
                votes[target]++;
            else if (p->action == PROTECT)
                game->last_guard_id = p->target_id;
            else if (p->action == SEER_CHECK)
                record_check(game, &game->players[target]);
        }
        p->action = NO_ACTION;
        p->target_id = 0;
    }

    // Chỉ bốc thăm giữa các mục tiêu cùng dẫn đầu và có phiếu.
    int highest = 0, count = 0;
    int64_t leaders[ROOM_SEATS];
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (!votes[i])
            continue;
        if (votes[i] > highest) {
            highest = votes[i];
            count = 0;
        }
        if (votes[i] == highest)
            leaders[count++] = game->players[i].id;
    }
    // Bảo Vệ chặn mục tiêu đã chốt, không bốc lại người khác.
    int64_t victim = count ? leaders[randombytes_uniform(count)] : 0;
    game->victim_id = victim == game->last_guard_id ? 0 : victim;
}

void night_resolve(Game *game)
{
    int64_t poisoned = 0;
    for (int i = 0; i < ROOM_SEATS; i++) {
        GamePlayer *p = &game->players[i];
        if (p->action == HEAL) {
            game->victim_id = 0;
            game->heal_used = true;
        } else if (p->action == POISON) {
            poisoned = p->target_id;
            game->poison_used = true;
        }
        p->action = NO_ACTION;
        p->target_id = 0;
    }

    // Ghi đồng thời để Phù Thủy bị cắn vẫn có thể dùng độc. Mỗi ghế chỉ chết một lần.
    for (int i = 0; i < ROOM_SEATS; i++) {
        GamePlayer *p = &game->players[i];
        if (p->id && (p->id == game->victim_id || p->id == poisoned))
            p->death_round = game->round;
    }
    game->victim_id = 0;
}
