#include "chat.h"
#include "../game/night.h"
#include <string.h>

static bool valid_text(const char *text)
{
    size_t count = 0;
    bool visible = false;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (*p < 32 || *p == 127)
            return false;
        if ((*p & 0xc0) != 0x80)
            count++;
        if (*p != ' ')
            visible = true;
    }
    return visible && count <= 300;
}

static void send_private(const Room *room, json_t *message, bool dead)
{
    json_object_set_new(message, "channel", json_string(dead ? "DEAD" : "WOLVES"));
    for (int i = 0; i < ROOM_SEATS; i++) {
        const GamePlayer *p = &room->game.players[i];
        bool member = dead ? p->death_round != 0 : p->role == WEREWOLF && !p->death_round;
        if (room->players[i] && member)
            room_event(room->players[i], "chat.message", json_incref(message));
    }
    json_decref(message);
}

const char *chat_send(Connection *c, const char *id, json_t *data, bool dead)
{
    const Game *g = &c->room->game;
    bool wolves = g->phase == NIGHT || g->phase == WITCH_TURN;
    const char *text;
    if (dead) {
        int seat = game_seat(g, c->user_id);
        if (g->phase == LOBBY || g->phase == FINISHED || !g->settings.dead_chat ||
            seat < 0 || !g->players[seat].death_round)
            return "CHAT_CLOSED";
    } else if (g->phase != LOBBY) {
        int seat = game_seat(g, c->user_id);
        if (seat < 0 || g->players[seat].death_round ||
            (wolves ? g->players[seat].role != WEREWOLF :
                      (g->phase != DISCUSS && g->phase != VOTE)))
            return "CHAT_CLOSED";
    }
    // Tin riêng luôn kèm ván và pha, không được rơi vào kênh công khai khi trễ.
    if (g->phase != LOBBY && (dead || wolves || json_object_size(data) != 1)) {
        const char *game_id;
        json_int_t phase_id;
        if (json_unpack(data, "{s:s,s:s,s:I!}", "text", &text, "gameId", &game_id, "phaseId", &phase_id))
            return "INVALID_COMMAND";
        if (strcmp(game_id, g->id) || phase_id != g->phase_id)
            return "STALE_PHASE";
    } else if (json_unpack(data, "{s:s!}", "text", &text)) {
        return "INVALID_COMMAND";
    }
    if (!valid_text(text))
        return "INVALID_MESSAGE";

    int64_t now = connection_time_ms();
    if (g->phase != LOBBY && now >= g->deadline_ms)
        return "STALE_PHASE";
    if (now >= c->chat_window) {
        c->chat_window = now + 5000;
        c->chat_count = 0;
    }
    if (c->chat_count >= 8)
        return "CHAT_RATE_LIMITED";
    c->chat_count++;

    // Chỉ lấy danh tính và phòng từ phiên đã được xác thực.
    room_ok(c, id, json_object());
    json_t *message = json_pack("{s:s,s:I,s:s,s:s}", "code", c->room->code,
                                "senderId", (json_int_t)c->user_id, "username", c->username, "text", text);
    if (wolves || dead)
        send_private(c->room, message, dead);
    else
        room_broadcast(c->room, "chat.message", message);
    return NULL;
}
