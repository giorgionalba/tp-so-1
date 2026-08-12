CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -g -Iinclude
LDFLAGS := -pthread -lrt

BIN_DIR := bin
OBJ_DIR := obj

SHARED_SRC := $(wildcard src/shared/*.c)
MASTER_SRC := $(wildcard src/master/*.c) $(SHARED_SRC)
VIEW_SRC   := $(wildcard src/view/*.c)   $(SHARED_SRC)
PLAYER_SRC := $(wildcard src/player/*.c) $(SHARED_SRC)

MASTER_OBJ := $(MASTER_SRC:%.c=$(OBJ_DIR)/%.o)
VIEW_OBJ   := $(VIEW_SRC:%.c=$(OBJ_DIR)/%.o)
PLAYER_OBJ := $(PLAYER_SRC:%.c=$(OBJ_DIR)/%.o)

.PHONY: all clean

all: $(BIN_DIR)/master $(BIN_DIR)/view $(BIN_DIR)/player

$(BIN_DIR)/master: $(MASTER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/view: $(VIEW_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/player: $(PLAYER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BIN_DIR) $(OBJ_DIR):
	mkdir -p $@

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)
