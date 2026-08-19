#include "loop.h"
#include "render.h"

#include <stdbool.h>

int view_run(GameState *state, GameSync *sync) {
    for (;;) {
        if (sem_wait(&sync->view_notify) == -1) {
            return -1;
        }

        view_render(state);
        bool game_over = state->game_over;

        if (sem_post(&sync->view_done) == -1) {
            return -1;
        }

        if (game_over) {
            return 0;
        }
    }
}
