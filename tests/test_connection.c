#include "net/connection.h"
#include "net/websocket.h"
#include "room/room.h"

#include <assert.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static void test_heartbeat(void)
{
    Connection client;
    connection_init(&client, 8080, false);
    assert(ws_upgrade(&client, "dGhlIHNhbXBsZSBub25jZQ=="));
    client.sent = client.length;
    int64_t due = client.deadline;
    assert(connection_tick(&client, due - 1) && !client.awaiting_pong);
    assert(connection_tick(&client, due) && client.awaiting_pong);
    assert(client.length == 2 && client.buffer[0] == 0x89 && client.buffer[1] == 0);
    client.sent = client.length;
    unsigned char pong[] = {0x8a, 0x80, 1, 2, 3, 4};
    assert(ws_receive(&client, pong, sizeof(pong)) == sizeof(pong));
    assert(!client.awaiting_pong);
    assert(connection_tick(&client, client.deadline));
    assert(!connection_tick(&client, client.deadline));
    puts("PASS: WebSocket heartbeat and pong timeout");
}

static void test_abandoned_room(void)
{
    static Connection members[6];
    json_t *empty = json_object();
    Connection *host = &members[0];
    for (int i = 0; i < 6; i++) {
        Connection *c = &members[i];
        connection_init(c, 8080, false);
        c->state = WEBSOCKET;
        c->user_id = i + 1;
        room_online(c);
        if (!i) {
            assert(!room_command(c, "1", "room.create", empty));
        } else {
            json_t *data = json_pack("{s:s}", "code", host->room->code);
            assert(!room_command(c, "2", "room.join", data));
            json_decref(data);
        }
    }
    assert(!room_command(host, "3", "game.start", empty));
    Room *room = host->room;
    json_t *data = json_pack("{s:s}", "gameId", room->game.id);
    assert(!room_command(host, "4", "auth.ticket", data));
    json_object_set_new(data, "ticket", json_string(room->tickets[ROOM_SEATS].value));
    room_offline(host);
    assert(!room->game.empty_timeout_ms);
    Connection newcomer = {0};
    const char *error = room_restore(&newcomer, data, room->tickets[ROOM_SEATS].expires);
    assert(error && !strcmp(error, "RESUME_EXPIRED") && !newcomer.user_id);
    for (int i = 1; i < 6; i++)
        room_offline(&members[i]);
    int64_t end = room->game.empty_timeout_ms;
    assert(end > 0 && room_tick(end - 1, 500) == 1 && room->code[0]);
    room_tick(end, 500);
    assert(!room->code[0] && !room->tickets[ROOM_SEATS].value[0]);
    json_decref(data);
    json_decref(empty);
    puts("PASS: ticket expiry and last disconnected room cleanup at deadline");
}

int main(void)
{
    int pair[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, pair) == 0);
    int capacity = 1024;
    assert(setsockopt(pair[0], SOL_SOCKET, SO_SNDBUF, &capacity, sizeof(capacity)) == 0);

    Connection client = {0};
    assert(connection_events(&client) == POLLIN);
    assert(connection_process(&client, pair[0], POLLIN)); // recv chưa có dữ liệu
    client.length = sizeof(client.buffer);
    for (size_t i = 0; i < client.length; i++)
        client.buffer[i] = (unsigned char)(i % 251);

    // Ép send ghi thiếu, rồi thử lại khi hàng đợi của kernel vẫn đầy.
    assert(connection_process(&client, pair[0], POLLOUT));
    size_t first = client.sent;
    assert(first > 0 && first < client.length);
    assert(connection_process(&client, pair[0], POLLOUT));
    assert(client.sent == first);
    assert(connection_events(&client) == POLLOUT);

    unsigned char received[sizeof(client.buffer)];
    size_t total = 0;
    while (total < client.length) {
        ssize_t n = recv(pair[1], received + total, sizeof(received) - total, 0);
        assert(n > 0);
        total += (size_t)n;
        if (total < client.length)
            assert(connection_process(&client, pair[0], POLLOUT));
    }
    assert(memcmp(received, client.buffer, total) == 0);
    assert(connection_events(&client) == POLLIN);
    close(pair[1]);
    assert(!connection_process(&client, pair[0], POLLHUP));
    close(pair[0]);
    puts("PASS: partial send, EAGAIN, byte order and EOF");
    test_heartbeat();
    test_abandoned_room();
    return 0;
}
