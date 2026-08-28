#ifndef SYNC_H
#define SYNC_H

#include "chompchamps.h"

int sync_init(GameSync *sync);
void sync_destroy(GameSync *sync);
int state_read_lock(GameSync *sync);
int state_read_unlock(GameSync *sync);
int state_writer_lock(GameSync *sync);
int state_writer_unlock(GameSync *sync);

#endif
