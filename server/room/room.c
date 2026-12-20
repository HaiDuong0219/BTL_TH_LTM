#include "room.h"
#include "chat.h"
#include "../game/view.h"
#include "../game/night.h"
#include "../game/vote.h"
#include "../net/websocket.h"

#include <sodium.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// Chỉ vòng lặp mạng quản lý các con trỏ này. Gỡ chúng trước khi tái sử dụng socket.
static Connection *online[MAX_CLIENTS];
static Room rooms[MAX_CLIENTS];
static bool lobby_changed;

static bool active(const Connection *c)
{
    return c && c->state == WEBSOCKET && c->user_id;
}

static void send_message(Connection *c, const char *id, const char *type, json_t *data)
{
    json_t *message = json_pack("{s:i,s:s,s:o}", "v", 1, "type", type, "data", data);
    if (id)
        json_object_set_new(message, "id", json_string(id));
    char payload[MAX_MESSAGE];
    size_t n = json_dumpb(message, payload, sizeof(payload), JSON_COMPACT);
    if (active(c) && n && n <= sizeof(payload))
        ws_frame(c, WS_TEXT, payload, n);
    json_decref(message);
}

void room_ok(Connection *c, const char *id, json_t *data)
{
    send_message(c, id, "ok", data);
}

void room_event(Connection *c, const char *type, json_t *data)
{
    send_message(c, NULL, type, data);
}

void room_broadcast(const Room *room, const char *type, json_t *data)
{
    send_message(room->host, NULL, type, json_incref(data));
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (room->players[i])
            send_message(room->players[i], NULL, type, json_incref(data));
    }
    json_decref(data);
}

static bool fast_mode(void)
{
    const char *value = getenv("MASOI_FAST");
    return value && !strcmp(value, "1");
}

json_t *room_settings(const Room *room)
{
    const GameSettings *s = &room->settings;
    return json_pack("{s:b,s:b,s:b,s:i,s:i,s:i,s:i,s:b}",
                     "deadChat", s->dead_chat, "allowSkip", s->allow_skip,
                     "revealOnDeath", s->reveal_on_death, "night", s->seconds[NIGHT],
                     "witch", s->seconds[WITCH_TURN], "discuss", s->seconds[DISCUSS],
                     "vote", s->seconds[VOTE], "fast", fast_mode());
}

static void publish_state(const Room *room)
{
    json_t *players = json_array();
    for (int i = 0; i < ROOM_SEATS; i++) {
        Connection *p = room->players[i];
        if (!p)
            continue;
        json_t *entry = json_pack("{s:I,s:s,s:i,s:b}", "id", (json_int_t)p->user_id,
                                  "name", p->username, "seat", i + 1, "online", 1);
        if (p->avatar)
            json_object_set_new(entry, "avatar", json_integer(p->avatar));
        json_array_append_new(players, entry);
    }
    json_t *state = json_pack("{s:s,s:I,s:s,s:i,s:o}", "code", room->code,
                              "hostId", (json_int_t)room->host->user_id,
                              "hostName", room->host->username, "capacity", ROOM_SEATS,
                              "players", players);
    json_object_set_new(state, "settings", room_settings(room));
    if (room->host->avatar)
        json_object_set_new(state, "hostAvatar", json_integer(room->host->avatar));
    room_broadcast(room, "room.state", state);
    lobby_changed = true;
}

static const char *update_settings(Room *room, const char *id, json_t *data)
{
    int reveal, dead_chat = room->settings.dead_chat, allow_skip = room->settings.allow_skip;
    json_int_t night, witch, discuss, vote;
    if (json_unpack(data, "{s:b,s?:b,s?:b,s:I,s:I,s:I,s:I!}", "revealOnDeath", &reveal,
                    "deadChat", &dead_chat, "allowSkip", &allow_skip,
                    "night", &night, "witch", &witch, "discuss", &discuss, "vote", &vote))
        return "INVALID_COMMAND";
    bool fast = fast_mode();
    if (!(night == 15 || night == 30 || night == 45 || night == 60 || (fast && night == 5)) ||
        !(witch == 10 || witch == 12 || witch == 15 || witch == 20 || (fast && witch == 2)) ||
        !(discuss == 30 || discuss == 60 || discuss == 90 || discuss == 120 || (fast && discuss == 6)) ||
        !(vote == 15 || vote == 30 || vote == 45 || vote == 60 || (fast && vote == 3)))
        return "INVALID_SETTINGS";

    GameSettings *s = &room->settings;
    s->reveal_on_death = reveal;
    s->dead_chat = dead_chat;
    s->allow_skip = allow_skip;
    s->seconds[NIGHT] = (int)night;
    s->seconds[WITCH_TURN] = (int)witch;
    s->seconds[DISCUSS] = (int)discuss;
    s->seconds[VOTE] = (int)vote;
    room_ok(room->host, id, json_object());
    publish_state(room);
    return NULL;
}

static Ticket *ticket_for(Connection *c)
{
    if (!c->room || c->room->game.phase == LOBBY)
        return NULL;
    int seat = c->room->host == c ? ROOM_SEATS : game_seat(&c->room->game, c->user_id);
    return seat < 0 ? NULL : &c->room->tickets[seat];
}

void room_revoke_ticket(Connection *c)
{
    Ticket *ticket = ticket_for(c);
    if (ticket)
        sodium_memzero(ticket, sizeof(*ticket));
}

static const char *issue_ticket(Connection *c, const char *id, json_t *data)
{
    const char *game_id;
    if (json_unpack(data, "{s:s!}", "gameId", &game_id))
        return "INVALID_COMMAND";
    Ticket *ticket = ticket_for(c);
    if (!ticket || strcmp(game_id, c->room->game.id))
        return "NO_GAME";
    unsigned char bytes[TICKET_BYTES];
    randombytes_buf(bytes, sizeof(bytes));
    sodium_bin2hex(ticket->value, sizeof(ticket->value), bytes, sizeof(bytes));
    sodium_memzero(bytes, sizeof(bytes));
    ticket->expires = 0;
    room_ok(c, id, json_pack("{s:s}", "ticket", ticket->value));
    return NULL;
}

static json_t *list_rooms(void)
{
    json_t *list = json_array();
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        if (!r->host || r->game.phase != LOBBY)
            continue;
        int count = 0;
        for (int j = 0; j < ROOM_SEATS; j++)
            count += r->players[j] != NULL;
        json_array_append_new(list, json_pack("{s:s,s:s,s:i,s:i}",
                              "code", r->code, "hostName", r->host->username,
                              "count", count, "capacity", ROOM_SEATS));
    }
    return json_pack("{s:o}", "rooms", list);
}

void room_refresh_lobby(void)
{
    if (!lobby_changed)
        return;
    lobby_changed = false;
    json_t *data = list_rooms();
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Connection *c = online[i];
        if (active(c) && c->watching_lobby && !c->room)
            send_message(c, NULL, "lobby.state", json_incref(data));
    }
    json_decref(data);
}

static Room *find_room(const char *code)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if ((rooms[i].host || rooms[i].game.phase != LOBBY) && !strcasecmp(rooms[i].code, code))
            return &rooms[i];
    }
    return NULL;
}

static void generate_code(char *code)
{
    const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    do {
        for (int i = 0; i < CODE_LENGTH; i++)
            code[i] = alphabet[randombytes_uniform(sizeof(alphabet) - 1)];
        code[CODE_LENGTH] = '\0';
    } while (find_room(code));
}

static void close_room(Room *r)
{
    for (int i = 0; i < ROOM_SEATS; i++) {
        Connection *p = r->players[i];
        if (p) {
            p->room = NULL;
            room_event(p, "room.closed", json_pack("{s:s}", "code", r->code));
        }
    }
    *r = (Room){0};
    lobby_changed = true;
}

static void leave(Connection *c)
{
    Room *r = c->room;
    if (!r)
        return;
    Ticket *ticket = ticket_for(c);
    c->room = NULL;
    if (r->game.phase != LOBBY) {
        // Trong ván chỉ tháo socket. Ghế và vai gắn với tài khoản.
        int64_t now = connection_time_ms();
        if (ticket && ticket->value[0])
            ticket->expires = now + RESUME_MS;
        if (r->host == c)
            r->host = NULL;
        bool empty = !r->host;
        for (int i = 0; i < ROOM_SEATS; i++) {
            if (r->players[i] == c)
                r->players[i] = NULL;
            if (r->players[i])
                empty = false;
        }
        if (empty)
            r->game.empty_timeout_ms = now + RESUME_MS;
        game_publish(r, now);
        return;
    }
    if (r->host == c) {
        close_room(r);
        return;
    }
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (r->players[i] == c) {
            r->players[i] = NULL;
            break;
        }
    }
    publish_state(r);
}

void room_online(Connection *c)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!online[i]) {
            online[i] = c;
            return;
        }
    }
}

void room_resume(Connection *c)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        if (r->game.phase == LOBBY)
            continue;
        Connection **slot = NULL;
        if (c->user_id == r->game.host_id)
            slot = &r->host;
        for (int j = 0; j < ROOM_SEATS; j++) {
            if (c->user_id == r->game.players[j].id)
                slot = &r->players[j];
        }
        if (!slot)
            continue;
        if (*slot)
            (*slot)->room = NULL;
        *slot = c;
        c->room = r;
        room_revoke_ticket(c);
        r->game.empty_timeout_ms = 0;
        return;
    }
}

const char *room_restore(Connection *c, json_t *data, int64_t now)
{
    const char *game_id, *value;
    if (c->user_id)
        return "ALREADY_LOGGED_IN";
    if (json_unpack(data, "{s:s,s:s!}", "gameId", &game_id, "ticket", &value) ||
        strlen(value) != 2 * TICKET_BYTES)
        return "INVALID_COMMAND";

    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        Game *g = &r->game;
        if (g->phase == LOBBY || strcmp(game_id, g->id))
            continue;
        for (int j = 0; j <= ROOM_SEATS; j++) {
            Ticket *ticket = &r->tickets[j];
            if (sodium_memcmp(ticket->value, value, 2 * TICKET_BYTES))
                continue;
            if (!ticket->expires)
                return "SESSION_ACTIVE";
            if (now >= ticket->expires)
                return "RESUME_EXPIRED";
            const GamePlayer *p = j < ROOM_SEATS ? &g->players[j] : NULL;
            c->user_id = p ? p->id : g->host_id;
            c->avatar = p ? p->avatar : g->host_avatar;
            strcpy(c->username, p ? p->name : g->host_name);
            room_online(c);
            room_resume(c);
            return NULL;
        }
    }
    return "RESUME_EXPIRED";
}

int room_tick(int64_t now, int max_wait)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        Game *g = &r->game;
        if (g->phase == LOBBY)
            continue;
        if (g->empty_timeout_ms && now >= g->empty_timeout_ms) {
            close_room(r);
            continue;
        }
        if (game_advance(g, now)) {
            if (g->phase == LOBBY) {
                sodium_memzero(r->tickets, sizeof(r->tickets));
                if (r->host)
                    publish_state(r);
                else
                    close_room(r);
                continue;
            }
            game_publish(r, now);
        }
        int64_t due = g->deadline_ms;
        if (g->empty_timeout_ms && g->empty_timeout_ms < due)
            due = g->empty_timeout_ms;
        if (due - now < max_wait)
            max_wait = (int)(due - now);
    }
    return max_wait;
}

void room_offline(Connection *c)
{
    leave(c);
    c->watching_lobby = false;
    c->chat_count = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (online[i] == c)
            online[i] = NULL;
    }
}

static const char *create(Connection *c, const char *id)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Room *r = &rooms[i];
        if (r->code[0])
            continue;
        generate_code(r->code);
        r->settings = game_defaults(fast_mode());
        r->host = c;
        c->room = r;
        c->watching_lobby = false;
        room_ok(c, id, json_pack("{s:s}", "code", r->code));
        publish_state(r);
        return NULL;
    }
    return "SERVER_BUSY";
}

static const char *join(Connection *c, const char *id, const char *code)
{
    Room *r = find_room(code);
    if (r && r->game.phase != LOBBY)
        return "GAME_IN_PROGRESS";
    if (!r || !active(r->host))
        return "ROOM_NOT_FOUND";
    for (int i = 0; i < ROOM_SEATS; i++) {
        if (r->players[i])
            continue;
        r->players[i] = c;
        c->room = r;
        c->watching_lobby = false;
        room_ok(c, id, json_pack("{s:i}", "seat", i + 1));
        publish_state(r);
        return NULL;
    }
    return "ROOM_FULL";
}

static const char *invite(Room *room, const char *id, const char *username)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Connection *target = online[i];
        if (!active(target) || strcasecmp(target->username, username))
            continue;
        if (target->room)
            return "PLAYER_BUSY";
        int seat = 0;
        while (seat < ROOM_SEATS && room->players[seat])
            seat++;
        if (seat == ROOM_SEATS)
            return "ROOM_FULL";
        send_message(target, NULL, "room.invited",
                     json_pack("{s:s,s:s}", "code", room->code, "hostName", room->host->username));
        room_ok(room->host, id, json_object());
        return NULL;
    }
    return "PLAYER_OFFLINE";
}

static const char *kick(Room *room, const char *id, int64_t target_id)
{
    for (int i = 0; i < ROOM_SEATS; i++) {
        Connection *p = room->players[i];
        if (p && p->user_id == target_id) {
            room_ok(room->host, id, json_object());
            send_message(p, NULL, "room.removed", json_pack("{s:s}", "code", room->code));
            leave(p);
            return NULL;
        }
    }
    return "INVALID_TARGET";
}

static const char *start_game(Room *r, const char *id)
{
    Game game = {.host_id = r->host->user_id, .host_avatar = r->host->avatar,
                 .settings = r->settings};
    strcpy(game.host_name, r->host->username);
    for (int i = 0; i < ROOM_SEATS; i++) {
        Connection *p = r->players[i];
        if (!p)
            continue;
        if (!active(p))
            return "PLAYER_OFFLINE";
        game.players[i].id = p->user_id;
        game.players[i].avatar = p->avatar;
        strcpy(game.players[i].name, p->username);
    }
    int64_t now = connection_time_ms();
    if (!game_start(&game, now, fast_mode()))
        return "NOT_ENOUGH_PLAYERS";
    r->game = game;
    lobby_changed = true;
    room_ok(r->host, id, json_pack("{s:s}", "gameId", game.id));
    game_publish(r, now);
    return NULL;
}

static const char *skip_discussion(Connection *c, const char *id, json_t *data)
{
    Game *g = &c->room->game;
    const char *game_id;
    json_int_t phase_id;
    int agree;
    if (g->phase == LOBBY)
        return "NO_GAME";
    if (json_unpack(data, "{s:s,s:I,s:b!}", "gameId", &game_id, "phaseId", &phase_id, "agree", &agree))
        return "INVALID_COMMAND";
    int64_t now = connection_time_ms();
    if (strcmp(g->id, game_id) || g->phase_id != phase_id || now >= g->deadline_ms)
        return "STALE_PHASE";
    int seat = game_seat(g, c->user_id);
    if (!g->settings.allow_skip || g->phase != DISCUSS || seat < 0 || g->players[seat].death_round)
        return "FORBIDDEN";
    bool changed = g->players[seat].skip != agree;
    g->players[seat].skip = agree;
    room_ok(c, id, json_pack("{s:b}", "accepted", 1));
    if (game_skip_ready(g)) {
        // Bắt đầu bỏ phiếu ngay, giữ trọn thời lượng VOTE.
        g->deadline_ms = now;
        game_advance(g, now);
        game_publish(c->room, now);
    } else if (changed) {
        game_publish_skips(c->room);
    }
    return NULL;
}

static const char *choose_action(Connection *c, const char *id, json_t *data, bool vote)
{
    Game *g = &c->room->game;
    const char *game_id, *action;
    json_int_t phase_id, target_id;
    if (g->phase == LOBBY)
        return "NO_GAME";
    if (vote) {
        if (json_unpack(data, "{s:s,s:I,s:I!}", "gameId", &game_id, "phaseId", &phase_id,
                        "targetId", &target_id))
            return "INVALID_COMMAND";
    } else if (json_unpack(data, "{s:s,s:I,s:s,s:I!}", "gameId", &game_id, "phaseId", &phase_id,
                           "action", &action, "targetId", &target_id)) {
        return "INVALID_COMMAND";
    }
    int64_t now = connection_time_ms();
    if (strcmp(g->id, game_id) || g->phase_id != phase_id || now >= g->deadline_ms)
        return "STALE_PHASE";
    const char *error = vote ? vote_choose(g, c->user_id, target_id) :
                               night_choose(g, c->user_id, action, target_id);
    if (error)
        return error;
    room_ok(c, id, json_pack("{s:b}", "accepted", 1));
    if (vote) {
        game_publish_votes(c->room);
    } else if (g->phase == NIGHT && g->players[game_seat(g, c->user_id)].role == WEREWOLF) {
        for (int i = 0; i < ROOM_SEATS; i++) {
            if (g->players[i].role == WEREWOLF && !g->players[i].death_round)
                game_send_state(c->room, c->room->players[i], now);
        }
    } else {
        game_send_state(c->room, c, now);
    }
    return NULL;
}

const char *room_command(Connection *c, const char *id, const char *type, json_t *data)
{
    const char *value;
    json_int_t target_id;
    if (!strcmp(type, "room.list") && !json_object_size(data)) {
        if (c->room)
            return "ALREADY_IN_ROOM";
        c->watching_lobby = true;
        room_ok(c, id, list_rooms());
        return NULL;
    }
    if (!strcmp(type, "room.create") && !json_object_size(data))
        return c->room ? "ALREADY_IN_ROOM" : create(c, id);
    if (!strcmp(type, "room.join") && !json_unpack(data, "{s:s!}", "code", &value))
        return c->room ? "ALREADY_IN_ROOM" : join(c, id, value);
    if (!c->room)
        return "NOT_IN_ROOM";
    Room *r = c->room;
    if (!strcmp(type, "auth.ticket"))
        return issue_ticket(c, id, data);
    if (!strcmp(type, "game.action"))
        return choose_action(c, id, data, false);
    if (!strcmp(type, "game.vote"))
        return choose_action(c, id, data, true);
    if (!strcmp(type, "game.skip"))
        return skip_discussion(c, id, data);
    if (!strcmp(type, "chat.dead") || !strcmp(type, "chat.send"))
        return chat_send(c, id, data, !strcmp(type, "chat.dead"));
    if (!strcmp(type, "game.start") || !strcmp(type, "game.stop")) {
        if (r->host != c)
            return "FORBIDDEN";
        if (json_object_size(data))
            return "INVALID_COMMAND";
        if (!strcmp(type, "game.start"))
            return r->game.phase == LOBBY ? start_game(r, id) : "GAME_IN_PROGRESS";
        if (r->game.phase == LOBBY)
            return "NO_GAME";
        if (r->game.winner != ONGOING)
            return "GAME_OVER";
        r->game = (Game){0};
        sodium_memzero(r->tickets, sizeof(r->tickets));
        room_ok(c, id, json_object());
        publish_state(r);
        return NULL;
    }
    if (!strcmp(type, "state.get") && !json_object_size(data)) {
        if (r->game.phase == LOBBY)
            return "NO_GAME";
        room_ok(c, id, json_object());
        game_send_state(r, c, connection_time_ms());
        return NULL;
    }
    if (r->game.phase != LOBBY)
        return "GAME_IN_PROGRESS";
    if (!strcmp(type, "room.leave") && !json_object_size(data)) {
        room_ok(c, id, json_object());
        leave(c);
        return NULL;
    }
    if (c->room->host != c)
        return "FORBIDDEN";
    if (!strcmp(type, "room.settings"))
        return update_settings(r, id, data);
    if (!strcmp(type, "room.invite") && !json_unpack(data, "{s:s!}", "username", &value))
        return invite(c->room, id, value);
    if (!strcmp(type, "room.kick") && !json_unpack(data, "{s:I!}", "targetId", &target_id))
        return kick(c->room, id, target_id);
    return "INVALID_COMMAND";
}
