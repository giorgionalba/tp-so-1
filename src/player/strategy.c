#include "strategy.h"
#include <stdio.h>

#define INVALID_MOVE 9

bool strategy_decide_move(const GameState *state, unsigned char id, unsigned char *move) {
    (void)state;
    (void)id;

    int c;
    do {
        c = getchar();
    } while (c == '\n');

    if(c == EOF) {
        return false;
    }

    *move = (c == '/') ? INVALID_MOVE : (unsigned char)(c - '0');

    return true;
}

  
bool strategy_decide_move2(const GameState *state, unsigned char id, unsigned char *move) {
    const Player *player = &state->players[id];
    int best_dir = -1;
    signed char best_reward = 0;

    for (unsigned char dir = 0; dir < NUM_DIRECTIONS; dir++) {
        int x = (int)player->x + MOVE_DX[dir];
        int y = (int)player->y + MOVE_DY[dir];

        if (x < 0 || x >= state->width || y < 0 || y >= state->height) {
            continue;
        }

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
