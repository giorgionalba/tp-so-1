#ifndef PIPES_H
#define PIPES_H

#include "chompchamps.h"

typedef struct {
    int read_fd;
    int write_fd;
} PlayerPipe;

int pipes_create(PlayerPipe pipes[], unsigned char player_count);
void pipes_close_all(PlayerPipe pipes[], unsigned char player_count);
void pipes_close_read(PlayerPipe pipes[], unsigned char player_id);

#endif
