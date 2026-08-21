#include "strategy.h"

bool strategy_decide_move(const GameState *state, unsigned char id, unsigned char *move) {
    const Player *player = &state->players[id];
    int best_dir = -1;
    signed char best_reward = 0;

    for (unsigned char dir = 0; dir < NUM_DIRECTIONS; dir++) {
        int x = (int)player->x + MOVE_DX[dir];
        int y = (int)player->y + MOVE_DY[dir];

        if (x < 0 || x >= state->width || y < 0 || y >= state->height) {
            continue;
        }

        /* Celdas con valor < CELL_REWARD_MIN (<=0) estan capturadas, no
         * son un destino valido. */
        signed char cell = state->board[(size_t)y * state->width + x];
        if (cell < CELL_REWARD_MIN) {
            continue;
        }

        if (best_dir == -1 || cell > best_reward) {
            best_dir = dir;
            best_reward = cell;
        }
    }

    if (best_dir == -1) {
        return false;
    }

    *move = (unsigned char)best_dir;
    return true;
}
