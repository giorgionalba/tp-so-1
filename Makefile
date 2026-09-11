CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -g -Iinclude
LDFLAGS := -pthread -lrt
VIEW_LDLIBS := -lncurses

BIN_DIR := bin
OBJ_DIR := obj

SHARED_SRC := $(wildcard src/shared/*.c)
MASTER_SRC := $(wildcard src/master/*.c src/master/children/*.c) $(SHARED_SRC)
VIEW_SRC   := $(wildcard src/view/*.c)   $(SHARED_SRC)
PLAYER_SRC := $(wildcard src/player/*.c) $(SHARED_SRC)
REMOTE_COMMON_SRC  := $(wildcard src/remote_common/*.c)
REMOTE_ADAPTER_SRC := $(wildcard src/remote_adapter/*.c) $(REMOTE_COMMON_SRC) $(SHARED_SRC)
REMOTE_PLAYER_SRC  := $(wildcard src/remote_player/*.c) $(REMOTE_COMMON_SRC) \
                      src/shared/args.c src/shared/movement.c src/player/strategy.c

MASTER_OBJ := $(MASTER_SRC:%.c=$(OBJ_DIR)/%.o)
VIEW_OBJ   := $(VIEW_SRC:%.c=$(OBJ_DIR)/%.o)
PLAYER_OBJ := $(PLAYER_SRC:%.c=$(OBJ_DIR)/%.o)
REMOTE_ADAPTER_OBJ := $(REMOTE_ADAPTER_SRC:%.c=$(OBJ_DIR)/%.o)
REMOTE_PLAYER_OBJ  := $(REMOTE_PLAYER_SRC:%.c=$(OBJ_DIR)/%.o)

.PHONY: all clean

all: $(BIN_DIR)/master $(BIN_DIR)/view $(BIN_DIR)/player $(BIN_DIR)/remote_adapter $(BIN_DIR)/remote_player

$(BIN_DIR)/master: $(MASTER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/view: $(VIEW_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(VIEW_LDLIBS)

$(BIN_DIR)/player: $(PLAYER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/remote_adapter: CFLAGS += -Isrc/remote_common
$(BIN_DIR)/remote_adapter: $(REMOTE_ADAPTER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/remote_player: CFLAGS += -Isrc/remote_common -Isrc/player
$(BIN_DIR)/remote_player: $(REMOTE_PLAYER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BIN_DIR) $(OBJ_DIR):
	mkdir -p $@

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)
