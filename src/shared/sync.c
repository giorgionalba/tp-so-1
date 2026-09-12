// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "sync.h"

#include <errno.h>
#include <stddef.h>

#define SYNC_SCALAR_SEM_COUNT 5
#define SYNC_SEM_COUNT (SYNC_SCALAR_SEM_COUNT + MAX_PLAYERS)

static int restore_errno_and_fail(int saved_errno) {
    errno = saved_errno;
    return -1;
}

static int sem_wait_retry(sem_t *sem) {
    int result;
    do {
        result = sem_wait(sem);
    } while (result == -1 && errno == EINTR);
    return result;
}

int sync_init(GameSync *sync) {
    sync->readers_count = 0;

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
            return restore_errno_and_fail(saved_errno);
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

int state_reader_lock(GameSync *sync) {
    if (sem_wait_retry(&sync->writer_mutex) == -1) {
        return -1;
    }

    if (sem_wait_retry(&sync->readers_count_mutex) == -1) {
        int saved_errno = errno;
        sem_post(&sync->writer_mutex);
        return restore_errno_and_fail(saved_errno);
    }

    sync->readers_count++;

    if (sync->readers_count == 1 && sem_wait_retry(&sync->state_mutex) == -1) {
        int saved_errno = errno;
        sync->readers_count--;
        sem_post(&sync->readers_count_mutex);
        sem_post(&sync->writer_mutex);
        return restore_errno_and_fail(saved_errno);
    }

    if (sem_post(&sync->readers_count_mutex) == -1) {
        int saved_errno = errno;
        sync->readers_count--;
        if (sync->readers_count == 0) {
            sem_post(&sync->state_mutex);
        }
        sem_post(&sync->writer_mutex);
        return restore_errno_and_fail(saved_errno);
    }

    if (sem_post(&sync->writer_mutex) == -1) {
        int saved_errno = errno;

        if (sem_wait_retry(&sync->readers_count_mutex) == 0) {
            sync->readers_count--;
            if (sync->readers_count == 0) {
                sem_post(&sync->state_mutex);
            }
            sem_post(&sync->readers_count_mutex);
        }
        return restore_errno_and_fail(saved_errno);
    }

    return 0;
}

int state_reader_unlock(GameSync *sync) {
    if (sem_wait_retry(&sync->readers_count_mutex) == -1) {
        return -1;
    }

    sync->readers_count--;

    int result = (sync->readers_count == 0) ? sem_post(&sync->state_mutex) : 0;

    if (sem_post(&sync->readers_count_mutex) == -1) {
        int saved_errno = errno;
        sync->readers_count++;
        return restore_errno_and_fail(saved_errno);
    }

    return result;
}

int state_writer_lock(GameSync *sync) {
    if (sem_wait_retry(&sync->writer_mutex) == -1) {
        return -1;
    }

    if (sem_wait_retry(&sync->state_mutex) == -1) {
        int saved_errno = errno;
        sem_post(&sync->writer_mutex);
        return restore_errno_and_fail(saved_errno);
    }

    return 0;
}

int state_writer_unlock(GameSync *sync) {
    int result = 0;
    if (sem_post(&sync->state_mutex) == -1) {
        result = -1;
    }
    if (sem_post(&sync->writer_mutex) == -1) {
        result = -1;
    }
    return result;
}
