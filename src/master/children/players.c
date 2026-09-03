#include "players.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define WIDTH_HEIGHT_STR_LEN 6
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

    char width_str[WIDTH_HEIGHT_STR_LEN];
    char height_str[WIDTH_HEIGHT_STR_LEN];
    char id_str[PLAYER_ID_STR_LEN];
    snprintf(width_str, sizeof(width_str), "%hu", width);
    snprintf(height_str, sizeof(height_str), "%hu", height);
    snprintf(id_str, sizeof(id_str), "%hhu", id);

    char *argv[] = {(char *)path, width_str, height_str, id_str, NULL};
    execv(path, argv);

    perror("execv");
    _exit(EXIT_FAILURE);
}

void players_kill_all(GameState *state, unsigned char count) {
    for (unsigned char id = 0; id < count; id++) {
        kill(state->players[id].pid, SIGKILL);
    }
    /* Los handlers de SIGTERM y SIGUSR1 se instalan sin SA_RESTART (ver
     * install_handler en signals.c), asi que cualquiera de las dos interrumpe
     * la espera con EINTR. Abandonarla ahi dejaria al hijo como zombie, de modo
     * que se reintenta hasta cosecharlo. */
    for (unsigned char id = 0; id < count; id++) {
        pid_t waited;
        do {
            waited = waitpid(state->players[id].pid, NULL, 0);
        } while (waited == -1 && errno == EINTR);
    }
}

int players_spawn(GameState *state, const char *player_paths[], PlayerPipe pipes[], unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        pid_t pid = fork();
        if (pid == -1) {
            int saved_errno = errno;
            players_kill_all(state, id);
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
