#ifndef SHM_H
#define SHM_H

#include "chompchamps.h"

int shm_create_state(unsigned short width, unsigned short height, GameState **state);
int shm_create_sync(GameSync **sync);
int shm_attach_state(unsigned short width, unsigned short height, GameState **state);
int shm_attach_sync(GameSync **sync);
void shm_unmap_state(GameState *state, unsigned short width, unsigned short height);
void shm_unmap_sync(GameSync *sync);
void shm_destroy_state(void);
void shm_destroy_sync(void);

#endif
