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

SHARED_SRC := $(wildcard src/shared/*.c)
MASTER_SRC := $(wildcard src/master/*.c src/master/children/*.c) $(SHARED_SRC)
VIEW_SRC   := $(wildcard src/view/*.c)   $(SHARED_SRC)
PLAYER_SRC := $(wildcard src/player/*.c) $(SHARED_SRC)
# Bonus: el remote_adapter tiene su propio bucle de protocolo (no reusa el de
# src/player/) para no tocar nada de lo obligatorio. remote_common es el codigo
# de red que comparten los dos binarios del bonus; no va en src/shared/ porque
# ese directorio entra entero en master, view y player, que no usan sockets.
REMOTE_COMMON_SRC  := $(wildcard src/remote_common/*.c)
REMOTE_ADAPTER_SRC := $(wildcard src/remote_adapter/*.c) $(REMOTE_COMMON_SRC) $(SHARED_SRC)
# El remote_player no accede a memoria compartida: linkea solo lo que precisa
# (nunca shm.c ni sync.c) y referencia strategy.c tal cual esta, sin moverla.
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

# -Isrc/player solo para este binario: strategy.h vive ahi y no se mueve.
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
