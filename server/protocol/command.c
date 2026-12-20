#include "command.h"
#include "../auth/worker.h"
#include "../net/websocket.h"
#include "../room/room.h"
#include "../game/view.h"

#include <jansson.h>
#include <sodium.h>
#include <string.h>
#include <strings.h>

static void reply(Connection *c, const char *id, const char *error)
{
    json_t *data;
    if (error)
        data = json_pack("{s:s}", "code", error);
    else if (c->user_id)
        data = json_pack("{s:I,s:s}", "userId", (json_int_t)c->user_id, "username", c->username);
    else
        data = json_object();

    if (!error && c->user_id && c->avatar)
        json_object_set_new(data, "avatar", json_integer(c->avatar));
    if (!error && c->room && c->room->game.phase != LOBBY)
        json_object_set_new(data, "inGame", json_true());
    json_t *response = json_pack("{s:i,s:s,s:o}", "v", 1, "type", error ? "error" : "ok",
                                 "data", data);
    if (id && *id && strlen(id) <= REQUEST_ID_LEN)
        json_object_set_new(response, "id", json_string(id));
    char buffer[1024];
    size_t length = json_dumpb(response, buffer, sizeof(buffer), JSON_COMPACT);
    if (length && length <= sizeof(buffer))
        ws_frame(c, WS_TEXT, buffer, length);
    json_decref(response);
}

static bool valid_name(const char *name)
{
    size_t n = strlen(name);
    return n >= 3 && n <= NAME_MAX_LEN &&
           strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == n;
}

static bool valid_password(const char *password)
{
    // WebSocket và Jansson đã kiểm tra UTF-8. Đếm điểm mã, không đếm byte.
    size_t count = 0;
    for (const unsigned char *p = (const unsigned char *)password; *p; p++) {
        if ((*p & 0xc0) != 0x80)
            count++;
    }
    return count >= 8 && count <= 128;
}

static bool rate_limited(Connection *c, const char *username)
{
    typedef struct {
        char name[NAME_MAX_LEN + 1];
        int64_t until;
        unsigned attempts;
    } Limit;
    static Limit limits[128];
    int64_t now = connection_time_ms();
    if (now >= c->auth_window) {
        c->auth_window = now + 60000;
        c->auth_count = 0;
    }
    if (c->auth_count >= 8)
        return true;
    c->auth_count++;

    // Giữ giới hạn theo tên kể cả khi trình duyệt mở kết nối mới.
    Limit *oldest = &limits[0];
    for (size_t i = 0; i < sizeof(limits) / sizeof(limits[0]); i++) {
        Limit *entry = &limits[i];
        if (now < entry->until && !strcasecmp(entry->name, username)) {
            if (entry->attempts >= 12)
                return true;
            entry->attempts++;
            return false;
        }
        if (entry->until < oldest->until)
            oldest = entry;
    }
    strcpy(oldest->name, username);
    oldest->attempts = 1;
    oldest->until = now + 60000;
    return false;
}

static void credentials(Connection *c, const char *id, AuthAction action, json_t *data)
{
    const char *name, *password;
    if (json_unpack(data, "{s:s,s:s!}", "username", &name, "password", &password)) {
        reply(c, id, "INVALID_COMMAND");
    } else if (c->user_id) {
        reply(c, id, "ALREADY_LOGGED_IN");
    } else if (!valid_name(name)) {
        reply(c, id, "INVALID_USERNAME");
    } else if (!valid_password(password)) {
        reply(c, id, "INVALID_PASSWORD");
    } else if (rate_limited(c, name)) {
        reply(c, id, "RATE_LIMITED");
    } else {
        AuthRequest request = {.action = action, .connection_id = c->connection_id};
        strcpy(request.id, id);
        strcpy(request.username, name);
        strcpy(request.password, password);
        if (worker_submit(&request))
            strcpy(c->pending_id, id);
        else
            reply(c, id, "SERVER_BUSY");
        sodium_memzero(&request, sizeof(request));
    }
}

static void set_avatar(Connection *c, const char *id, json_t *data)
{
    json_int_t value;
    if (!c->user_id)
        reply(c, id, "NOT_AUTHENTICATED");
    else if (c->room)
        reply(c, id, "ALREADY_IN_ROOM");
    else if (json_unpack(data, "{s:I!}", "avatar", &value) || value < 1 || value > AVATAR_COUNT)
        reply(c, id, "INVALID_COMMAND");
    else {
        AuthRequest request = {.action = SET_AVATAR, .connection_id = c->connection_id,
                               .user_id = c->user_id, .avatar = (int)value};
        strcpy(request.id, id);
        if (worker_submit(&request))
            strcpy(c->pending_id, id);
        else
            reply(c, id, "SERVER_BUSY");
    }
}

void command_handle(Connection *c)
{
    json_t *root = json_loadb((const char *)c->message, c->message_size,
                              JSON_REJECT_DUPLICATES, NULL);
    if (!root) {
        reply(c, NULL, "INVALID_JSON");
        return;
    }

    const char *id = json_string_value(json_object_get(root, "id"));
    const char *type;
    json_int_t version;
    json_t *data;
    if (json_unpack(root, "{s:I,s:s,s:s,s:o!}", "v", &version, "id", &id,
                    "type", &type, "data", &data) ||
        version != 1 || !*id || strlen(id) > REQUEST_ID_LEN || !json_is_object(data)) {
        reply(c, id, "INVALID_COMMAND");
    } else if (!c->public_host && !strcmp(type, "echo") && json_object_size(data) == 1 &&
               json_is_string(json_object_get(data, "text"))) {
        ws_frame(c, WS_TEXT, c->message, c->message_size);
    } else if (c->pending_id[0]) {
        reply(c, id, "AUTH_PENDING");
    } else if (!strcmp(type, "profile.avatar")) {
        set_avatar(c, id, data);
    } else if (!strcmp(type, "auth.register") || !strcmp(type, "auth.login")) {
        credentials(c, id, !strcmp(type, "auth.login") ? LOGIN : REGISTER, data);
    } else if (!strcmp(type, "auth.logout") && !json_object_size(data)) {
        bool authenticated = c->user_id != 0;
        room_revoke_ticket(c);
        room_offline(c);
        c->user_id = 0;
        c->avatar = 0;
        c->username[0] = '\0';
        reply(c, id, authenticated ? NULL : "NOT_AUTHENTICATED");
    } else if (!strcmp(type, "auth.me") && !json_object_size(data)) {
        reply(c, id, c->user_id ? NULL : "NOT_AUTHENTICATED");
    } else if (!strcmp(type, "auth.resume")) {
        int64_t now = connection_time_ms();
        room_tick(now, 0);
        const char *error = room_restore(c, data, now);
        reply(c, id, error);
        if (!error)
            game_publish(c->room, now);
    } else if (!strcmp(type, "auth.ticket") || !strncmp(type, "room.", 5) ||
               !strcmp(type, "chat.send") || !strcmp(type, "game.action") ||
               !strcmp(type, "chat.dead") || !strcmp(type, "game.skip") ||
               !strcmp(type, "game.start") || !strcmp(type, "game.stop") ||
               !strcmp(type, "game.vote") || !strcmp(type, "state.get")) {
        room_tick(connection_time_ms(), 0);
        const char *error = c->user_id ? room_command(c, id, type, data) : "NOT_AUTHENTICATED";
        if (error)
            reply(c, id, error);
    } else {
        reply(c, id, "INVALID_COMMAND");
    }
    json_decref(root);
}

void command_auth_result(Connection *c, const AuthResult *result)
{
    c->pending_id[0] = '\0';
    const char *error = NULL;
    switch (result->status) {
    case AUTH_OK:
        c->avatar = result->avatar;
        if (result->action == LOGIN) {
            c->user_id = result->user_id;
            strcpy(c->username, result->username);
            room_online(c);
            room_resume(c);
        }
        break;
    case NAME_TAKEN: error = "USERNAME_TAKEN"; break;
    case INVALID_CREDENTIALS: error = "INVALID_CREDENTIALS"; break;
    case STORAGE_ERROR: error = "STORAGE_ERROR"; break;
    }
    reply(c, result->id, error);
    if (c->room && c->room->game.phase != LOBBY)
        game_publish(c->room, connection_time_ms());
}
