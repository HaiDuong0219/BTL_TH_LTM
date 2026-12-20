CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -g
PORT ?= 8080
ROUNDS ?= 30
SERVER = build/server
SOURCES = server/main.c server/net/loop.c server/net/connection.c server/net/tls.c server/net/http.c \
          server/net/websocket.c server/protocol/command.c server/auth/account.c server/auth/worker.c \
          server/room/room.c server/room/chat.c server/game/game.c server/game/night.c server/game/vote.c server/game/view.c
GAME_OBJECTS = build/game/game.o build/game/night.o build/game/vote.o
OBJECTS = $(SOURCES:server/%.c=build/%.o)
LOCAL_JANSSON = $(wildcard build/deps/usr/lib/*/libjansson.a)
ifneq ($(LOCAL_JANSSON),)
LDLIBS += $(LOCAL_JANSSON)
else
LDLIBS += -ljansson
endif
CPPFLAGS += -pthread -Ibuild/deps/usr/include
LDLIBS += $(or $(wildcard build/deps/usr/lib/*/libsqlite3.a),-lsqlite3) \
          $(or $(wildcard build/deps/usr/lib/*/libsodium.a),-lsodium) -lssl -lcrypto -pthread -lm -ldl

.PHONY: all run run-echo demo-game demo-night demo-vote demo-reconnect test test-net test-ws test-auth test-room test-game test-night test-vote test-ui test-integration test-load clean
all: $(SERVER)

.PHONY: online online-demo
online online-demo: PORT = 0
online online-demo: $(SERVER)
	@exec python3 -u scripts/online.py --port "$(PORT)" $(if $(filter online-demo,$@),--demo)

.PHONY: run-internet demo-internet run-tls test-internet check-internet
run-internet demo-internet: PORT = 9180
run-internet: $(SERVER)
	./$(SERVER) --tunnel "$${PUBLIC_HOST:?Set PUBLIC_HOST}" $(PORT)

demo-internet: $(SERVER)
	python3 tests/demo_game.py ./$(SERVER) $(PORT) --tunnel "$${PUBLIC_HOST:?Set PUBLIC_HOST}" --vote

run-tls: PORT = 8443
run-tls: $(SERVER)
	./$(SERVER) --tls "$${PUBLIC_HOST:-localhost}" "$${TLS_CERT:?Set TLS_CERT}" "$${TLS_KEY:?Set TLS_KEY}" $(PORT)

test-internet: $(SERVER)
	python3 tests/test_internet.py ./$(SERVER)
	PYTHONPATH=scripts python3 tests/test_online_storage.py

check-internet:
	python3 tests/check_internet.py "$${PUBLIC_HOST:?Set PUBLIC_HOST}"

.PHONY: run-lan demo-lan test-lan
run-lan demo-lan: $(SERVER)
	bash scripts/lan.sh $@ $(PORT)

test-lan: $(SERVER)
	python3 tests/test_lan.py ./$(SERVER)

$(SERVER): $(OBJECTS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

build/%.o: server/%.c
	@mkdir -p $(@D)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

run: $(SERVER)
	./$(SERVER) $(PORT)

run-echo: $(SERVER)
	./$(SERVER) --echo $(PORT)

test: test-net test-ws test-auth test-room test-game test-night test-vote test-ui test-integration test-lan test-internet

test-integration: $(SERVER)
	python3 tests/test_integration.py ./$(SERVER)

test-load: $(SERVER)
	python3 tests/test_load.py ./$(SERVER) $(ROUNDS)

test-ui: $(SERVER)
	python3 tests/test_avatar.py ./$(SERVER)

demo-game: $(SERVER)
	python3 tests/demo_game.py ./$(SERVER) $(PORT)

demo-night: $(SERVER)
	python3 tests/demo_game.py ./$(SERVER) $(PORT) --night

demo-vote: $(SERVER)
	python3 tests/demo_game.py ./$(SERVER) $(PORT) --vote

.PHONY: demo-interactions
demo-interactions: $(SERVER)
	python3 tests/demo_game.py ./$(SERVER) $(PORT) --interactions

build/server_disconnect: tests/disconnect.c $(OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -Wl,--wrap=send $^ $(LDLIBS) -o $@

demo-reconnect: build/server_disconnect
	python3 tests/demo_game.py ./build/server_disconnect $(PORT)

build/test_vote: tests/test_vote.c $(GAME_OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Iserver $(LDFLAGS) $^ $(LDLIBS) -o $@

.PHONY: test-interactions
test-interactions: test-game test-night test-vote

test-vote: $(SERVER) build/test_vote
	./build/test_vote
	python3 tests/test_vote.py ./$(SERVER)

build/test_night: tests/test_night.c $(GAME_OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Iserver $(LDFLAGS) $^ $(LDLIBS) -o $@

test-night: $(SERVER) build/test_night
	./build/test_night
	python3 tests/test_night.py ./$(SERVER)

build/test_game: tests/test_game.c $(GAME_OBJECTS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -Iserver $(LDFLAGS) $^ $(LDLIBS) -o $@

test-game: $(SERVER) build/test_game
	./build/test_game
	python3 tests/test_game.py ./$(SERVER)

test-room: $(SERVER)
	python3 tests/test_room.py ./$(SERVER)

test-auth: $(SERVER)
	python3 tests/test_auth.py ./$(SERVER)

test-ws: $(SERVER)
	python3 tests/test_ws.py ./$(SERVER)

build/test_connection: tests/test_connection.c $(filter-out build/main.o build/net/loop.o,$(OBJECTS))
	$(CC) $(CPPFLAGS) $(CFLAGS) -Iserver $(LDFLAGS) $^ $(LDLIBS) -o $@

test-net: $(SERVER) build/test_connection
	./build/test_connection
	python3 tests/test_net.py ./$(SERVER)

clean:
	rm -f $(SERVER) build/server_disconnect build/test_connection build/test_game build/test_night build/test_vote $(OBJECTS) $(OBJECTS:.o=.d)

-include $(OBJECTS:.o=.d)
