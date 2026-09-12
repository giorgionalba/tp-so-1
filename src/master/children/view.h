#ifndef VIEW_H
#define VIEW_H

#include "pipes.h"

#include <stdbool.h>
#include <sys/types.h>

#define NO_VIEW_PID (-1)

int view_spawn(const char *view_path, unsigned short width, unsigned short height, PlayerPipe pipes[],
                unsigned char player_count, pid_t *view_pid);

int view_has_exited(pid_t view_pid, bool *exited);

#endif
