#ifndef BOARD_H
#define BOARD_H

#include "chompchamps.h"

#include <stdbool.h>

void board_generate_rewards(GameState *state, unsigned int seed);
void board_place_players(GameState *state, unsigned char player_count);
bool board_apply_move(GameState *state, unsigned char id, unsigned char dir);
void board_update_blocked_players(GameState *state, unsigned char player_count);

#endif
