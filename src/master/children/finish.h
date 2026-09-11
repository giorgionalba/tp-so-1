#ifndef FINISH_H
#define FINISH_H

#include "chompchamps.h"
#include "pipes.h"

#include <sys/types.h>

int finish_wait_children(const GameState *state, GameSync *sync, const PlayerPipe pipes[], pid_t view_pid,
                          unsigned char player_count);

void finish_abort_children(GameState *state, GameSync *sync, PlayerPipe pipes[], pid_t view_pid,
                            unsigned char player_count);

#endif
