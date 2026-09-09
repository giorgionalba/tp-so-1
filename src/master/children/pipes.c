// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "pipes.h"

#include <errno.h>
#include <unistd.h>

static void close_fd(int *fd) {
    if (*fd >= 0) {
        close(*fd);
        *fd = -1;
    }
}

int pipes_create(PlayerPipe pipes[], unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        int fds[2];
        if (pipe(fds) == -1) {
            int saved_errno = errno;
            for (unsigned char done = 0; done < id; done++) {
                close_fd(&pipes[done].read_fd);
                close_fd(&pipes[done].write_fd);
            }
            errno = saved_errno;
            return -1;
        }
        pipes[id].read_fd = fds[0];
        pipes[id].write_fd = fds[1];
    }
    return 0;
}

void pipes_close_all(PlayerPipe pipes[], unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        close_fd(&pipes[id].read_fd);
        close_fd(&pipes[id].write_fd);
    }
}

void pipes_close_read(PlayerPipe pipes[], unsigned char player_id) {
    close_fd(&pipes[player_id].read_fd);
}
