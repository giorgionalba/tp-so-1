#include "sync.h"

#include <errno.h>
#include <stddef.h>

/*
 * Semaforos individuales (no arrays) dentro de GameSync: view_notify,
 * view_done, writer_mutex, state_mutex, readers_count_mutex.
 * Si se agrega/quita alguno, actualizar este numero.
 */
#define SYNC_SCALAR_SEM_COUNT 5
#define SYNC_SEM_COUNT (SYNC_SCALAR_SEM_COUNT + MAX_PLAYERS)

int sync_init(GameSync *sync) {
    sync->readers_count = 0;

    /*
     * Se listan todos los semaforos junto con su valor inicial para
     * poder inicializarlos (y, si algo falla, destruirlos) en un solo
     * lugar, en vez de repetir el mismo bloque if/rollback 14 veces.
     */
    sem_t *sems[SYNC_SEM_COUNT];
    unsigned int values[SYNC_SEM_COUNT];
    int count = 0;

    sems[count] = &sync->view_notify;
    values[count++] = 0;

    sems[count] = &sync->view_done;
    values[count++] = 0;

    sems[count] = &sync->writer_mutex;
    values[count++] = 1;

    sems[count] = &sync->state_mutex;
    values[count++] = 1;

    sems[count] = &sync->readers_count_mutex;
    values[count++] = 1;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        sems[count] = &sync->player_turn[i];
        values[count++] = 1;
    }

    for (int i = 0; i < count; i++) {
        /* pshared=1: el semaforo se comparte entre procesos distintos */
        if (sem_init(sems[i], 1, values[i]) == -1) {
            int saved_errno = errno;
            for (int j = 0; j < i; j++) {
                sem_destroy(sems[j]);
            }
            errno = saved_errno;
            return -1;
        }
    }

    return 0;
}

void sync_destroy(GameSync *sync) {
    sem_destroy(&sync->view_notify);
    sem_destroy(&sync->view_done);
    sem_destroy(&sync->writer_mutex);
    sem_destroy(&sync->state_mutex);
    sem_destroy(&sync->readers_count_mutex);
    for (int i = 0; i < MAX_PLAYERS; i++) {
        sem_destroy(&sync->player_turn[i]);
    }
}
