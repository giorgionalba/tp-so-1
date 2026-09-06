#ifndef VIEW_LOOP_H
#define VIEW_LOOP_H

#include "chompchamps.h"

/* Igual que el player: state llega mapeado de solo lectura. */
int view_loop_run(const GameState *state, GameSync *sync);

#endif
