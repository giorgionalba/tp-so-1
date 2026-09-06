#ifndef PLAYER_LOOP_H
#define PLAYER_LOOP_H

#include "chompchamps.h"

/* state se mapea de solo lectura (shm_attach_state usa PROT_READ): el player
 * nunca escribe el estado, solo manda su movimiento por el pipe. */
int player_loop_run(const GameState *state, GameSync *sync, unsigned char id);

#endif
