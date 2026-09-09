#ifndef ADAPTER_LOOP_H
#define ADAPTER_LOOP_H

#include "chompchamps.h"

#include <stdbool.h>

typedef struct {
    void *ctx;
    bool (*decide_move)(void *ctx, const GameState *state, unsigned char id, unsigned char *move);
} MoveProvider;

int adapter_run(GameState *state, GameSync *sync, unsigned char id, unsigned short width,
                 unsigned short height, const MoveProvider *provider);

#endif
