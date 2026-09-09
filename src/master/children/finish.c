// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "finish.h"

#include "view.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>

#define EXIT_DESCRIPTION_LEN 64

static bool player_is_live(const PlayerPipe *pipe) {
    return pipe->read_fd != -1;
}

static int release_live_players(const PlayerPipe pipes[], GameSync *sync, unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        if (!player_is_live(&pipes[id])) {
            continue;
        }
        if (sem_post(&sync->player_turn[id]) == -1) {
            return -1;
        }
    }

    return 0;
}

static int wait_child(pid_t pid, int *status) {
    pid_t waited;
    do {
        waited = waitpid(pid, status, 0);
    } while (waited == -1 && errno == EINTR);

    return waited == -1 ? -1 : 0;
}

static void format_exit_description(int status, char *buffer, size_t size) {
    if (WIFSIGNALED(status)) {
        int signum = WTERMSIG(status);
        snprintf(buffer, size, "signaled (%d: %s)", signum, strsignal(signum));
        return;
    }

    snprintf(buffer, size, "exited (%d)", WEXITSTATUS(status));
}

static int wait_view(pid_t view_pid) {
    if (view_pid == NO_VIEW_PID) {
        return 0;
    }

    int status;
    if (wait_child(view_pid, &status) == -1) {
        return -1;
    }

    char description[EXIT_DESCRIPTION_LEN];
    format_exit_description(status, description, sizeof(description));
    printf("View %s\n", description);

    return 0;
}

static int wait_players(const GameState *state, unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        const Player *player = &state->players[id];

        int status;
        if (wait_child(player->pid, &status) == -1) {
            return -1;
        }

        char description[EXIT_DESCRIPTION_LEN];
        format_exit_description(status, description, sizeof(description));
        printf("Player %s (%u) %s with a score of %u / %u / %u\n", player->name, (unsigned int)id,
               description, player->score, player->valid_moves, player->invalid_moves);
    }

    return 0;
}

int finish_wait_children(const GameState *state, GameSync *sync, const PlayerPipe pipes[], pid_t view_pid,
                          unsigned char player_count) {
    if (release_live_players(pipes, sync, player_count) == -1) {
        return -1;
    }

    if (wait_view(view_pid) == -1) {
        return -1;
    }

    return wait_players(state, player_count);
}

static void wake_children(GameState *state, GameSync *sync, PlayerPipe pipes[], pid_t view_pid,
                           unsigned char player_count) {
    state->game_over = true;

    bool live[MAX_PLAYERS];
    for (unsigned char id = 0; id < player_count; id++) {
        live[id] = player_is_live(&pipes[id]);
    }

    pipes_close_all(pipes, player_count);

    for (unsigned char id = 0; id < player_count; id++) {
        if (live[id]) {
            sem_post(&sync->player_turn[id]);
        }
    }

    if (view_pid != NO_VIEW_PID) {
        sem_post(&sync->view_notify);
    }
}

void finish_abort_children(GameState *state, GameSync *sync, PlayerPipe pipes[], pid_t view_pid,
                            unsigned char player_count) {
    wake_children(state, sync, pipes, view_pid, player_count);
    wait_view(view_pid);
    wait_players(state, player_count);
}
