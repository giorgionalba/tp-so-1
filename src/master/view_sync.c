#include "view_sync.h"
#include "sync.h"

#include <errno.h>
#include <time.h>

#define MS_PER_SEC 1000
#define NS_PER_MS 1000000L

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

    /* sem_wait_retry, no sem_wait a secas: una senal (SIGTERM/SIGUSR1)
     * llegando justo aca no debe cortar la espera como si fuera un error. */
    if (sem_wait_retry(&sync->view_done) == -1) {
        return -1;
    }

    struct timespec delay = ms_to_timespec(delay_ms);
    if (nanosleep(&delay, NULL) == -1 && errno != EINTR) {
        return -1;
    }

    return 0;
}
