#include "view_sync.h"

#include <errno.h>
#include <time.h>

#define MS_PER_SEC 1000
#define NS_PER_MS 1000000L
#define NS_PER_SEC 1000000000L

/*
 * Cada cuanto se despierta la espera de view_done para comprobar que la vista
 * siga viva. No es un timeout de error: si la vista esta viva simplemente se
 * vuelve a esperar, asi que no acota cuanto puede tardar en imprimir, solo
 * cuanto tarda el master en enterarse de que se murio.
 *
 * Tampoco es espera activa: entre chequeo y chequeo el proceso esta bloqueado
 * en el kernel dentro de sem_timedwait, sin consumir CPU.
 */
#define VIEW_LIVENESS_CHECK_MS 250

static struct timespec ms_to_timespec(unsigned int ms) {
    struct timespec ts = {
        .tv_sec = ms / MS_PER_SEC,
        .tv_nsec = (long)(ms % MS_PER_SEC) * NS_PER_MS,
    };
    return ts;
}

/*
 * Instante absoluto, ms milisegundos en el futuro, en la escala de reloj que
 * exige sem_timedwait(3): CLOCK_REALTIME, no la CLOCK_MONOTONIC que usa el
 * resto del master. La diferencia no importa aca, un salto del reloj de pared
 * solo adelanta o atrasa un chequeo de liveness.
 */
static int realtime_deadline(unsigned int ms, struct timespec *deadline) {
    if (clock_gettime(CLOCK_REALTIME, deadline) == -1) {
        return -1;
    }

    deadline->tv_sec += ms / MS_PER_SEC;
    deadline->tv_nsec += (long)(ms % MS_PER_SEC) * NS_PER_MS;
    if (deadline->tv_nsec >= NS_PER_SEC) {
        deadline->tv_sec++;
        deadline->tv_nsec -= NS_PER_SEC;
    }

    return 0;
}

/*
 * El chequeo de liveness va antes de la espera y no despues: si la vista fallo
 * el execv ya estaba muerta antes del primer view_notify, y asi se detecta sin
 * pagar el plazo.
 */
static int wait_view_done(GameSync *sync, pid_t view_pid, bool *view_gone) {
    *view_gone = false;

    for (;;) {
        bool exited;
        if (view_has_exited(view_pid, &exited) == -1) {
            return -1;
        }
        if (exited) {
            *view_gone = true;
            return 0;
        }

        struct timespec deadline;
        if (realtime_deadline(VIEW_LIVENESS_CHECK_MS, &deadline) == -1) {
            return -1;
        }

        if (sem_timedwait(&sync->view_done, &deadline) == 0) {
            return 0;
        }

        /* EINTR: una señal interrumpio la espera (ver signals.h); el semaforo
         * no cambio, hay que volver a esperarlo y no abortar la partida.
         * ETIMEDOUT: vencio el plazo, toca rechequear si la vista sigue viva. */
        if (errno != EINTR && errno != ETIMEDOUT) {
            return -1;
        }
    }
}

void view_notifier_init(ViewNotifier *view, pid_t view_pid, unsigned int delay_ms) {
    view->pid = view_pid;
    view->delay_ms = delay_ms;
    view->gone = false;
}

int view_notify(GameSync *sync, ViewNotifier *view) {
    if (view->pid == NO_VIEW_PID || view->gone) {
        return 0;
    }

    if (sem_post(&sync->view_notify) == -1) {
        return -1;
    }

    if (wait_view_done(sync, view->pid, &view->gone) == -1) {
        return -1;
    }
    if (view->gone) {
        return 0;
    }

    struct timespec delay = ms_to_timespec(view->delay_ms);
    if (nanosleep(&delay, NULL) == -1 && errno != EINTR) {
        return -1;
    }

    return 0;
}
