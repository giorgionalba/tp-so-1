#ifndef SYNC_H
#define SYNC_H

#include "chompchamps.h"

int sync_init(GameSync *sync);
void sync_destroy(GameSync *sync);
int state_read_lock(GameSync *sync);
int state_read_unlock(GameSync *sync);
int state_writer_lock(GameSync *sync);
int state_writer_unlock(GameSync *sync);

/* sem_wait reintentando ante EINTR: una senal (SIGTERM/SIGUSR1) llegando a
 * mitad de una espera no debe abortarla como si fuera un error real.
 * Publica para que view_sync.c la use igual que el resto de sync.c. */
int sem_wait_retry(sem_t *sem);

#endif
