#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* Digitos maximos de un unsigned short (65535) + '\0'. */
#define WIDTH_HEIGHT_STR_LEN 6

/*
 * Codigo que corre en el hijo tras el fork: hace exec del binario de la
 * vista. No retorna: en exito reemplaza la imagen del proceso; en error,
 * termina el proceso con _exit (no exit, para no re-flushear los
 * buffers de stdio heredados del padre).
 */
static _Noreturn void view_child_exec(const char *view_path, unsigned short width, unsigned short height,
                                       PlayerPipe pipes[], unsigned char player_count) {
    /* Ver el comentario de view_spawn en view.h: la vista no necesita
     * ninguno de estos descriptores, asi que se cierran antes del execv
     * igual que ya hace cada jugador con los pipes del resto. */
    pipes_close_all(pipes, player_count);

    char width_str[WIDTH_HEIGHT_STR_LEN];
    char height_str[WIDTH_HEIGHT_STR_LEN];
    snprintf(width_str, sizeof(width_str), "%hu", width);
    snprintf(height_str, sizeof(height_str), "%hu", height);

    char *argv[] = {(char *)view_path, width_str, height_str, NULL};
    execv(view_path, argv);

    perror("execv");
    _exit(EXIT_FAILURE);
}

int view_spawn(const char *view_path, unsigned short width, unsigned short height, PlayerPipe pipes[],
                unsigned char player_count, pid_t *view_pid) {
    pid_t pid = fork();
    if (pid == -1) {
        return -1;
    }

    if (pid == 0) {
        view_child_exec(view_path, width, height, pipes, player_count);
    }

    *view_pid = pid;
    return 0;
}
