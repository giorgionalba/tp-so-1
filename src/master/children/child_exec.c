// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "child_exec.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/* "65535" + '\0': el maximo de un unsigned short. */
#define WIDTH_HEIGHT_STR_LEN 6

_Noreturn void child_exec_board_args(const char *path, unsigned short width, unsigned short height,
                                      const char *extra_arg) {
    char width_str[WIDTH_HEIGHT_STR_LEN];
    char height_str[WIDTH_HEIGHT_STR_LEN];
    snprintf(width_str, sizeof(width_str), "%hu", width);
    snprintf(height_str, sizeof(height_str), "%hu", height);

    /*
     * Con extra_arg == NULL el argv queda {path, w, h, NULL, NULL} y execv
     * corta en el primer NULL, asi que el mismo arreglo sirve para la vista
     * (3 argumentos) y para un jugador (4).
     */
    char *argv[] = {(char *)path, width_str, height_str, (char *)extra_arg, NULL};
    execv(path, argv);

    perror("execv");
    _exit(EXIT_FAILURE);
}
