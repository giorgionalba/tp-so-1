#include "view_sync.h"

#include <errno.h>
#include <time.h>

/* Para convertir delay_ms (milisegundos) a struct timespec. */
#define MS_PER_SEC 1000
#define NS_PER_MS 1000000L

/* Convierte una cantidad de milisegundos al struct timespec que espera
 * nanosleep(): segundos completos en tv_sec, el resto en tv_nsec
 * expresado en nanosegundos. */
static struct timespec ms_to_timespec(unsigned int ms) {
    struct timespec ts = {
        .tv_sec = ms / MS_PER_SEC,
        .tv_nsec = (long)(ms % MS_PER_SEC) * NS_PER_MS,
    };
    return ts;
}

int view_sync(GameSync *sync, unsigned int delay_ms) {
    if (sem_post(&sync->view_notify) == -1) {
        return -1;
    }

    if (sem_wait(&sync->view_done) == -1) {
        return -1;
    }

    struct timespec delay = ms_to_timespec(delay_ms);
    if (nanosleep(&delay, NULL) == -1 && errno != EINTR) {
        return -1;
    }

    return 0;
}
