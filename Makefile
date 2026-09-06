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
# src/player/) para no tocar nada de lo obligatorio, pero si referencia
# strategy.c tal cual esta, sin moverlo ni duplicarlo, para el stub sin TCP.
REMOTE_ADAPTER_SRC := $(wildcard src/remote_adapter/*.c) $(SHARED_SRC) src/player/strategy.c

MASTER_OBJ := $(MASTER_SRC:%.c=$(OBJ_DIR)/%.o)
VIEW_OBJ   := $(VIEW_SRC:%.c=$(OBJ_DIR)/%.o)
PLAYER_OBJ := $(PLAYER_SRC:%.c=$(OBJ_DIR)/%.o)
REMOTE_ADAPTER_OBJ := $(REMOTE_ADAPTER_SRC:%.c=$(OBJ_DIR)/%.o)

.PHONY: all clean

all: $(BIN_DIR)/master $(BIN_DIR)/view $(BIN_DIR)/player $(BIN_DIR)/remote_adapter

$(BIN_DIR)/master: $(MASTER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BIN_DIR)/view: $(VIEW_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(VIEW_LDLIBS)

$(BIN_DIR)/player: $(PLAYER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

# -Isrc/player solo para este binario: strategy.h vive ahi y no se mueve.
$(BIN_DIR)/remote_adapter: CFLAGS += -Isrc/player
$(BIN_DIR)/remote_adapter: $(REMOTE_ADAPTER_OBJ) | $(BIN_DIR)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJ_DIR)/%.o: %.c | $(OBJ_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

$(BIN_DIR) $(OBJ_DIR):
	mkdir -p $@

clean:
	rm -rf $(BIN_DIR) $(OBJ_DIR)
