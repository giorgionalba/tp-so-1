// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "players.h"

#include "child_exec.h"
#include "finish.h"
#include "view.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define PLAYER_ID_STR_LEN 4

static const char *path_basename(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

void players_init_names(GameState *state, const char *player_paths[], unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        const char *base = path_basename(player_paths[id]);

        size_t i = 0;
        for (; i < PLAYER_NAME_LEN - 1 && base[i] != '\0'; i++) {
            state->players[id].name[i] = base[i];
        }
        state->players[id].name[i] = '\0';
    }
}

static _Noreturn void player_child_exec(const char *path, unsigned short width, unsigned short height,
                                         unsigned char id, PlayerPipe pipes[], unsigned char player_count) {
    if (dup2(pipes[id].write_fd, STDOUT_FILENO) == -1) {
        perror("dup2");
        _exit(EXIT_FAILURE);
    }

    pipes_close_all(pipes, player_count);

    char id_str[PLAYER_ID_STR_LEN];
    snprintf(id_str, sizeof(id_str), "%hhu", id);

    child_exec_board_args(path, width, height, id_str);
}

int players_spawn(GameState *state, GameSync *sync, const char *player_paths[], PlayerPipe pipes[],
                   unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        pid_t pid = fork();
        if (pid == -1) {
            int saved_errno = errno;
            finish_abort_children(state, sync, pipes, NO_VIEW_PID, id);
            errno = saved_errno;
            return -1;
        }

        if (pid == 0) {
            player_child_exec(player_paths[id], state->width, state->height, id, pipes, player_count);
        }

        state->players[id].pid = pid;
        close(pipes[id].write_fd);
        pipes[id].write_fd = -1;
    }

    return 0;
}
