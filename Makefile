CC ?= cc
CFLAGS ?= -O2 -std=c17 -Wall -Wextra -Wpedantic
CPPFLAGS += -Isrc
SDL2_LIBS ?= $(shell pkg-config --libs sdl2 2>/dev/null || echo -Wl,-l:libSDL2-2.0.so.0)
LDLIBS += $(SDL2_LIBS) -lm

GAME_SRC := src/main.c src/game.c src/scenarios.c src/savegame.c src/font.c src/term_font.c src/boot_scene.c src/host_model.c src/leaderboard_client.c src/leaderboard_proto.c
GAME_OBJ := $(GAME_SRC:.c=.o)
SERVER_SRC := src/leaderboard_server.c src/leaderboard_proto.c src/term_font.c
SERVER_OBJ := $(SERVER_SRC:.c=.o)
BIN := ninja-sre
LB_BIN := ninja-sre-leaderboard

# Native installation location. Override PREFIX, BINDIR or DESTDIR as needed.
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
DESTDIR ?=

all: $(BIN) $(LB_BIN)
$(BIN): $(GAME_OBJ)
	$(CC) $(GAME_OBJ) -o $@ $(LDLIBS)
$(LB_BIN): $(SERVER_OBJ)
	$(CC) $(SERVER_OBJ) -o $@ $(LDLIBS)

# Install only the native executables. Snapcraft has its own packaging rules.
install: all
	install -d "$(DESTDIR)$(BINDIR)"
	install -m 755 "$(BIN)" "$(DESTDIR)$(BINDIR)/$(BIN)"
	install -m 755 "$(LB_BIN)" "$(DESTDIR)$(BINDIR)/$(LB_BIN)"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/$(BIN)" "$(DESTDIR)$(BINDIR)/$(LB_BIN)"

run: $(BIN)
	./$(BIN)
leaderboard: $(LB_BIN)
	./$(LB_BIN)

audit:
	python3 tools/audit_scenarios.py

clean:
	rm -f $(GAME_OBJ) $(SERVER_OBJ) $(BIN) $(LB_BIN)

.PHONY: all install uninstall run leaderboard audit clean

snap:
	snapcraft

.PHONY: snap

# Contributor tooling (requires clang-format; not needed for compilation).
# The generated pixel-art and font tables are intentionally excluded.
FORMAT_SOURCES := $(filter-out src/boot_scene.c src/term_font.c src/font.c,$(wildcard src/*.c)) $(wildcard src/*.h)

format:
	clang-format -i $(FORMAT_SOURCES)

format-check:
	clang-format --dry-run --Werror $(FORMAT_SOURCES)

.PHONY: format format-check
