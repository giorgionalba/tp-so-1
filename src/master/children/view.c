// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "view.h"

#include "child_exec.h"

#include <sys/wait.h>
#include <unistd.h>

static _Noreturn void view_child_exec(const char *view_path, unsigned short width, unsigned short height,
                                       PlayerPipe pipes[], unsigned char player_count) {
    pipes_close_all(pipes, player_count);
    child_exec_board_args(view_path, width, height, NULL);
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

    siginfo_t info;
    info.si_pid = 0;

    if (waitid(P_PID, (id_t)view_pid, &info, WEXITED | WNOHANG | WNOWAIT) == -1) {
        return -1;
    }

    *exited = info.si_pid != 0;
    return 0;
}
