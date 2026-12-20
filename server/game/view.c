#include "view.h"
#include "night.h"
#include "vote.h"

static json_t *public_players(const Room *room)
{
    json_t *players = json_array();
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &room->game.players[i];
        if (!p->id)
            continue;
        json_t *entry = json_pack("{s:I,s:s,s:i,s:b,s:b}", "id", (json_int_t)p->id,
                                  "name", p->name, "seat", i + 1, "alive", !p->death_round,
                                  "online", room->players[i] != NULL);
        if (p->avatar)
            json_object_set_new(entry, "avatar", json_integer(p->avatar));
        if (p->death_round)
            json_object_set_new(entry, "deathRound", json_integer(p->death_round));
        if (room->game.phase == FINISHED || (p->death_round && room->game.settings.reveal_on_death))
            json_object_set_new(entry, "role", json_string(game_role_name(p->role)));
        json_array_append_new(players, entry);
    }
    return players;
}

static void add_role_info(const Game *game, const GamePlayer *p, json_t *self)
{
    json_t *actions = json_object_get(self, "actions");
    if (game->phase == VOTE && !p->death_round) {
        json_array_append_new(actions, json_string("VOTE"));
        if (p->vote_id)
            json_object_set_new(self, "choice", json_pack("{s:s,s:I}", "action", "VOTE",
                                                          "targetId", (json_int_t)p->vote_id));
    }
    for (Action a = WOLF_PICK; a <= POISON; a++) {
        if (night_allowed(game, p, a))
            json_array_append_new(actions, json_string(night_action_name(a)));
    }
    if (p->action != NO_ACTION)
        json_object_set_new(self, "choice", json_pack("{s:s,s:I}", "action",
                            night_action_name(p->action), "targetId", (json_int_t)p->target_id));
    if (p->role == SEER) {
        json_t *checks = json_array();
        for (int i = 0; i < game->check_count; i++) {
            const SeerCheck *check = &game->checks[i];
            json_array_append_new(checks, json_pack("{s:I,s:I,s:s}", "round", (json_int_t)check->round,
                                  "targetId", (json_int_t)check->target_id, "role", game_role_name(check->role)));
        }
        json_object_set_new(self, "checks", checks);
    } else if (p->role == GUARD && game->last_guard_id) {
        json_object_set_new(self, "lastGuardId", json_integer(game->last_guard_id));
    } else if (p->role == WITCH) {
        json_object_set_new(self, "healLeft", json_boolean(!game->heal_used));
        json_object_set_new(self, "poisonLeft", json_boolean(!game->poison_used));
        if (night_allowed(game, p, HEAL))
            json_object_set_new(self, "victimId", json_integer(game->victim_id));
    }
}

static json_t *private_view(const Game *game, int64_t user_id)
{
    json_t *self = json_pack("{s:I,s:[]}", "id", (json_int_t)user_id, "actions");
    if (game->phase == FINISHED)
        return self;
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &game->players[i];
        if (p->id != user_id)
            continue;
        json_object_set_new(self, "role", json_string(game_role_name(p->role)));
        add_role_info(game, p, self);
        if (p->role == WEREWOLF) {
            json_t *allies = json_array();
            json_t *picks = !p->death_round && game->phase == NIGHT ? json_array() : NULL;
            for (int j = 0; j < ROOM_SEATS; j++) {
                const GamePlayer *other = &game->players[j];
                if (i != j && other->id && other->role == WEREWOLF)
                    json_array_append_new(allies, json_integer(other->id));
                if (picks && other->id && !other->death_round && other->role == WEREWOLF)
                    json_array_append_new(picks, json_pack("{s:I,s:I}", "id", (json_int_t)other->id,
                                          "targetId", (json_int_t)other->target_id));
            }
            if (picks)
                json_object_set_new(self, "wolfPicks", picks);
            json_object_set_new(self, "wolfIds", allies);
        }
        break;
    }
    return self;
}

static json_t *skip_json(const Game *game)
{
    json_t *seats = json_array();
    for (int i = 0; i < ROOM_SEATS; i++)
        if (game->players[i].skip)
            json_array_append_new(seats, json_integer(i + 1));
    return json_pack("{s:i,s:o}", "required", game_skip_required(game), "seats", seats);
}

void game_publish_skips(const Room *room)
{
    const Game *g = &room->game;
    room_broadcast(room, "game.skips", json_pack("{s:s,s:I,s:o}", "gameId", g->id,
                   "phaseId", (json_int_t)g->phase_id, "skip", skip_json(g)));
}

static json_t *ballot_json(const Ballot *ballot)
{
    json_t *targets = json_array();
    for (int i = 0; i < ROOM_SEATS; i++)
        json_array_append_new(targets, json_integer(ballot->targets[i]));
    json_t *data = json_pack("{s:I,s:i,s:o}", "round", (json_int_t)ballot->round,
                             "required", ballot->required, "targets", targets);
    if (ballot->skipped)
        json_object_set_new(data, "skipped", json_true());
    if (ballot->status)
        json_object_set_new(data, "status", json_string(ballot->status));
    if (ballot->eliminated_seat)
        json_object_set_new(data, "eliminatedSeat", json_integer(ballot->eliminated_seat));
    return data;
}

void game_publish_votes(const Room *room)
{
    const Game *g = &room->game;
    Ballot ballot = vote_snapshot(g);
    // Chỉ gửi phiếu công khai, không phát tán self hoặc hành động ban đêm.
    room_broadcast(room, "game.votes", json_pack("{s:s,s:I,s:o}", "gameId", g->id,
                   "phaseId", (json_int_t)g->phase_id, "ballot", ballot_json(&ballot)));
}

static json_t *vote_result(const Game *game)
{
    json_t *counts = json_array();
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (game->votes[i] > 0)
            json_array_append_new(counts, json_pack("{s:I,s:i}", "id", (json_int_t)game->players[i].id,
                                                     "votes", game->votes[i]));
    }
    const Ballot *last = &game->history[game->history_count - 1];
    json_t *result = json_pack("{s:s,s:o,s:i}", "status", last->status, "counts", counts,
                              "required", last->required);
    if (game->eliminated_id)
        json_object_set_new(result, "eliminatedId", json_integer(game->eliminated_id));
    return result;
}

void game_send_state(const Room *room, Connection *viewer, int64_t now)
{
    if (!viewer || viewer->state != WEBSOCKET || viewer->room != room)
        return;
    const Game *game = &room->game;
    int64_t left = game->deadline_ms > now ? game->deadline_ms - now : 0;
    json_t *state = json_pack("{s:s,s:s,s:I,s:s,s:b,s:i,s:s,s:I,s:I,s:i,s:I}",
                              "code", room->code, "gameId", game->id,
                              "hostId", (json_int_t)game->host_id, "hostName", game->host_name,
                              "hostOnline", room->host != NULL, "capacity", ROOM_SEATS,
                              "phase", game_phase_name(game->phase),
                              "phaseId", (json_int_t)game->phase_id, "round", (json_int_t)game->round,
                              "durationMs", game_duration(game), "remainingMs", (json_int_t)left);
    json_object_set_new(state, "players", public_players(room));
    json_object_set_new(state, "settings", room_settings(room));
    if (game->phase == DISCUSS && game->settings.allow_skip)
        json_object_set_new(state, "skip", skip_json(game));
    if (game->phase == VOTE) {
        Ballot ballot = vote_snapshot(game);
        json_object_set_new(state, "ballot", ballot_json(&ballot));
    }
    if (game->history_count) {
        json_t *history = json_array();
        for (int i = 0; i < game->history_count; i++)
            json_array_append_new(history, ballot_json(&game->history[i]));
        json_object_set_new(state, "voteHistory", history);
    }
    if (game->host_avatar)
        json_object_set_new(state, "hostAvatar", json_integer(game->host_avatar));
    if (game->phase >= DAWN) {
        json_t *deaths = json_array();
        // Công bố theo số ghế, không tiết lộ nguyên nhân hay thứ tự bị chọn.
        for (int i = 0; i < ROOM_SEATS; i++) {
            const GamePlayer *p = &game->players[i];
            if (p->id && p->death_round == game->round && p->id != game->eliminated_id)
                json_array_append_new(deaths, json_integer(p->id));
        }
        json_object_set_new(state, "deaths", deaths);
    }
    json_object_set_new(state, "self", private_view(game, viewer->user_id));
    if (game->vote_closed)
        json_object_set_new(state, "voteResult", vote_result(game));
    if (game->phase == FINISHED) {
        const char *winner = game->winner == VILLAGE_WIN ? "VILLAGE" :
                             game->winner == WOLVES_WIN ? "WOLVES" : "DRAW";
        json_object_set_new(state, "winner", json_string(winner));
        room_event(viewer, "game.result", state);
    } else {
        room_event(viewer, "game.state", state);
    }
}

void game_publish(const Room *room, int64_t now)
{
    // Không dùng room_broadcast cho game.state vì self khác nhau theo người xem.
    game_send_state(room, room->host, now);
    for (int i = 0; i < ROOM_SEATS; i++)
        game_send_state(room, room->players[i], now);
}
