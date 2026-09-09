// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "view_loop.h"
#include "screen.h"

#include <stdbool.h>

int view_loop_run(const GameState *state, GameSync *sync) {
    for (;;) {
        if (sem_wait(&sync->view_notify) == -1) {
            return -1;
        }

        screen_draw(state);
        bool game_over = state->game_over;

        if (sem_post(&sync->view_done) == -1) {
            return -1;
        }

        if (game_over) {
            return 0;
        }
    }
}
