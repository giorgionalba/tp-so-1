#ifndef PLAYERS_H
#define PLAYERS_H

#include "chompchamps.h"
#include "pipes.h"

void players_init_names(GameState *state, const char *player_paths[], unsigned char player_count);
int players_spawn(GameState *state, GameSync *sync, const char *player_paths[], PlayerPipe pipes[],
                   unsigned char player_count);

#endif
