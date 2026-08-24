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

/*
 * Restaura el errno guardado antes del rollback (las llamadas de rollback
 * pueden pisarlo) y devuelve -1. Evita repetir "errno = saved_errno;
 * return -1;" en cada rama de error de este archivo.
 */
static int restore_errno_and_fail(int saved_errno) {
    errno = saved_errno;
    return -1;
}

/*
 * Envoltorio de sem_wait que reintenta automaticamente ante EINTR: el
 * master instala handlers para SIGTERM/SIGUSR1 que quedan desbloqueados
 * todo el tiempo (ver signals.h), asi que cualquier sem_wait de este
 * archivo puede recibir EINTR sin que eso sea un error real ni deba
 * abortar la operacion de lectura/escritura en curso -- el estado del
 * semaforo no cambio, solo hay que volver a intentarlo.
 */
static int sem_wait_retry(sem_t *sem) {
    int result;
    do {
        result = sem_wait(sem);
    } while (result == -1 && errno == EINTR);
    return result;
}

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

int state_read_lock(GameSync *sync) {
    /* writer_mutex tambien lo toma cada lector al entrar: si un escritor
     * esta esperando, ya lo tomo el, y ningun lector nuevo puede colarse
     * adelante suyo. Es lo que evita la inanicion del escritor. */
    if (sem_wait_retry(&sync->writer_mutex) == -1) {
        return -1;
    }

    if (sem_wait_retry(&sync->readers_count_mutex) == -1) {
        int saved_errno = errno;
        sem_post(&sync->writer_mutex);
        return restore_errno_and_fail(saved_errno);
    }

    sync->readers_count++;
    /* Solo el primer lector en entrar bloquea state_mutex: mientras haya
     * al menos un lector adentro, el resto no vuelve a tocar ese mutex. */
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
        /* readers_count_mutex ya se libero arriba: hay que volver a
         * tomarlo para deshacer el registro de este lector. */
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

int state_read_unlock(GameSync *sync) {
    if (sem_wait_retry(&sync->readers_count_mutex) == -1) {
        return -1;
    }

    sync->readers_count--;
    /* El ultimo lector en salir libera state_mutex, dejando pasar a un
     * escritor que este esperando. */
    int result = (sync->readers_count == 0) ? sem_post(&sync->state_mutex) : 0;

    if (sem_post(&sync->readers_count_mutex) == -1) {
        int saved_errno = errno;
        sync->readers_count++;
        return restore_errno_and_fail(saved_errno);
    }

    return result;
}

int state_writer_lock(GameSync *sync) {
    /* A diferencia de un lector, el escritor mantiene writer_mutex tomado
     * durante toda la escritura: es lo que le impide a nuevos lectores
     * colarse mientras el espera o escribe, evitando su inanicion. */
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
    /* Se intenta liberar ambos aunque el primero falle (caso extremo,
     * solo posible ante un uso incorrecto de los semaforos), para no
     * dejar ninguno tomado de mas. */
    int result = 0;
    if (sem_post(&sync->state_mutex) == -1) {
        result = -1;
    }
    if (sem_post(&sync->writer_mutex) == -1) {
        result = -1;
    }
    return result;
}
