#include "view.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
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

int view_has_exited(pid_t view_pid, bool *exited) {
    if (view_pid == NO_VIEW_PID) {
        *exited = false;
        return 0;
    }

    /* Con WNOHANG y ningun hijo que reportar, waitid devuelve 0 sin tocar la
     * estructura: limpiar si_pid de antemano es lo que permite distinguir
     * "no paso nada" de "termino". */
    siginfo_t info;
    info.si_pid = 0;

    /* WNOWAIT: mira sin cosechar, para no robarle el hijo al waitpid de
     * finish_wait_children (que quedaria con ECHILD y no podria reportar
     * como termino la vista). */
    if (waitid(P_PID, (id_t)view_pid, &info, WEXITED | WNOHANG | WNOWAIT) == -1) {
        return -1;
    }

    *exited = info.si_pid != 0;
    return 0;
}
