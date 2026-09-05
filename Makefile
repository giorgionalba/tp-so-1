CC      := gcc
# _POSIX_C_SOURCE=200809L habilita las declaraciones POSIX.1-2008
# (ftruncate, shm_open, sem_init, sigaction, pselect, ...) que -std=c11
# por si solo no expone en glibc.
CFLAGS  := -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -g -Iinclude
LDFLAGS := -pthread -lrt
# Solo la vista usa ncurses. La imagen de la catedra trae la libreria pero no
# sus headers: hace falta instalar libncurses-dev en el contenedor (ver README).
VIEW_LDLIBS := -lncurses

BIN_DIR := bin
OBJ_DIR := obj

# src/shared/ agrupa codigo comun, pero no todos los binarios necesitan todo:
# view no juega (no le hace falta movement.c) y master no decide movimientos
# (no le hace falta strategy.c/player_loop.c). Separar por grupo evita
# linkear en cada binario codigo que nunca va a llamar.
IPC_SRC      := src/shared/shm.c src/shared/sync.c
ARGS_SRC     := src/shared/args.c
MOVEMENT_SRC := src/shared/movement.c
PLAYER_PROTO_SRC := src/shared/strategy.c src/shared/player_loop.c

MASTER_SRC := $(wildcard src/master/*.c src/master/children/*.c) $(IPC_SRC) $(ARGS_SRC) $(MOVEMENT_SRC)
VIEW_SRC   := $(wildcard src/view/*.c)   $(IPC_SRC) $(ARGS_SRC)
PLAYER_SRC := $(wildcard src/player/*.c) $(IPC_SRC) $(ARGS_SRC) $(MOVEMENT_SRC) $(PLAYER_PROTO_SRC)

MASTER_OBJ := $(MASTER_SRC:%.c=$(OBJ_DIR)/%.o)
VIEW_OBJ   := $(VIEW_SRC:%.c=$(OBJ_DIR)/%.o)
PLAYER_OBJ := $(PLAYER_SRC:%.c=$(OBJ_DIR)/%.o)

.PHONY: all clean

all: $(BIN_DIR)/master $(BIN_DIR)/view $(BIN_DIR)/player

$(BIN_DIR)/master: $(MASTER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/view: $(VIEW_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(VIEW_LDLIBS)

$(BIN_DIR)/player: $(PLAYER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BIN_DIR) $(OBJ_DIR):
	mkdir -p $@

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)
