// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "player_loop.h"
#include "strategy.h"
#include "sync.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <unistd.h>

static int ignore_sigpipe(void) {
    struct sigaction action;
    action.sa_handler = SIG_IGN;
    action.sa_flags = 0;
    if (sigemptyset(&action.sa_mask) == -1) {
        return -1;
    }

    return sigaction(SIGPIPE, &action, NULL);
}

static int player_write_move(unsigned char move, bool *master_gone) {
    *master_gone = false;

    ssize_t written = write(STDOUT_FILENO, &move, 1);
    if (written == 1) {
        return 0;
    }

    if (written == -1 && errno == EPIPE) {
        *master_gone = true;
        return 0;
    }

    return -1;
}

int player_loop_run(const GameState *state, GameSync *sync, unsigned char id) {
    if (ignore_sigpipe() == -1) {
        return -1;
    }

    for (;;) {
        if (sem_wait(&sync->player_turn[id]) == -1) {
            return -1;
        }

        if (state_reader_lock(sync) == -1) {
            return -1;
        }

        bool game_over = state->game_over;
        unsigned char move = 0;
        bool has_move = !game_over && strategy_decide_move(state, id, &move);

        if (state_reader_unlock(sync) == -1) {
            return -1;
        }

        if (game_over || !has_move) {
            return 0;
        }

        bool master_gone;
        if (player_write_move(move, &master_gone) == -1) {
            return -1;
        }
        if (master_gone) {
            return 0;
        }
    }
}
