#ifndef STRATEGY_H
#define STRATEGY_H

#include "chompchamps.h"

#include <stdbool.h>

bool strategy_decide_move(const GameState *state, unsigned char id, unsigned char *move);

#endif
