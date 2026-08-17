#include "players.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* Digitos maximos de un unsigned short (65535) + '\0'. */
#define WIDTH_HEIGHT_STR_LEN 6
/* Digitos maximos de un unsigned char (255) + '\0'. */
#define PLAYER_ID_STR_LEN 4

/*
 * Devuelve un puntero al nombre de archivo al final de `path`, sin el
 * directorio (ej. "bin/jugador_greedy" -> "jugador_greedy"). No usa
 * basename(3) porque su version POSIX (<libgen.h>) puede modificar el
 * string de entrada, y path viene de config.player_paths (apunta a argv,
 * no se debe mutar).
 */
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

/*
 * Codigo que corre en el hijo tras el fork: redirige su pipe a stdout,
 * cierra los descriptores heredados que no le corresponden y hace exec
 * del binario del jugador. No retorna: en exito reemplaza la imagen del
 * proceso; en error, termina el proceso con _exit (no exit, para no
 * re-flushear los buffers de stdio heredados del padre).
 */
static _Noreturn void player_child_exec(const char *path, unsigned short width, unsigned short height,
                                         unsigned char id, PlayerPipe pipes[], unsigned char player_count) {
    if (dup2(pipes[id].write_fd, STDOUT_FILENO) == -1) {
        perror("dup2");
        _exit(EXIT_FAILURE);
    }
    /*
     * Cierra ambos extremos de todos los pipes (los propios ya
     * duplicados a stdout y los del resto). Reusa pipes_close_all en vez
     * de un loop propio porque ya maneja de forma segura los descriptores
     * que el padre puso en -1 tras spawnear jugadores anteriores (los
     * hereda el hijo via fork), algo que un close() crudo no contempla.
     */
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

/*
 * Deshace un players_spawn parcial: mata (SIGKILL) y espera (waitpid) a
 * los primeros `count` jugadores ya creados en state->players.
 */
static void kill_spawned_players(GameState *state, unsigned char count) {
    for (unsigned char id = 0; id < count; id++) {
        kill(state->players[id].pid, SIGKILL);
    }
    for (unsigned char id = 0; id < count; id++) {
        waitpid(state->players[id].pid, NULL, 0);
    }
}

int players_spawn(GameState *state, const char *player_paths[], PlayerPipe pipes[], unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        pid_t pid = fork();
        if (pid == -1) {
            int saved_errno = errno;
            kill_spawned_players(state, id);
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
