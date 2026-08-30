#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define WIDTH_HEIGHT_STR_LEN 6

static _Noreturn void view_child_exec(const char *view_path, unsigned short width, unsigned short height,
                                       PlayerPipe pipes[], unsigned char player_count) {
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
