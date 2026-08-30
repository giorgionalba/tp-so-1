#ifndef GAME_LOOP_H
#define GAME_LOOP_H

#include "chompchamps.h"
#include "children/pipes.h"

#include <stdbool.h>

int game_loop_run(GameState *state, GameSync *sync, PlayerPipe pipes[], unsigned char player_count,
                   unsigned int delay_ms, unsigned int timeout_sec, bool has_view);

#endif
