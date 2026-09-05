#include "player_loop.h"
#include "strategy.h"
#include "sync.h"

#include <stdbool.h>
#include <unistd.h>

int player_run(GameState *state, GameSync *sync, unsigned char id) {
    for (;;) {
        if (sem_wait(&sync->player_turn[id]) == -1) {
            return -1;
        }

        if (state_read_lock(sync) == -1) {
            return -1;
        }

        bool game_over = state->game_over;
        unsigned char move = 0;
        bool has_move = !game_over && strategy_decide_move(state, id, &move);

        if (state_read_unlock(sync) == -1) {
            return -1;
        }

        if (game_over || !has_move) {
            return 0;
        }

        if (write(STDOUT_FILENO, &move, 1) != 1) {
            return -1;
        }
    }
}
