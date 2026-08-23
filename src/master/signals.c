#include "signals.h"

#include <stddef.h> /* NULL, para el tercer argumento de sigaction */

/*
 * volatile sig_atomic_t es el unico tipo que el estandar garantiza que
 * se puede leer y escribir de forma atomica entre el handler y el flujo
 * normal del programa: volatile impide que el compilador cachee el valor
 * en un registro (el loop nunca veria el cambio hecho por el handler), y
 * sig_atomic_t garantiza que la escritura no se parta en varios accesos.
 */
static volatile sig_atomic_t got_sigterm = 0;

/*
 * Lo unico que hace el handler es marcar el flag: dentro de un manejador
 * de señales solo se pueden invocar funciones async-signal-safe (ver
 * signal-safety(7)), asi que toda la logica real -terminar el juego,
 * notificar a la vista, tomar semaforos- ocurre en el loop principal,
 * que consulta el flag via signals_got_sigterm().
 */
static void sigterm_handler(int signum) {
    (void)signum; /* el handler solo se instala para SIGTERM */
    got_sigterm = 1;
}

int signals_setup_sigterm(sigset_t *pselect_mask) {
    struct sigaction action;
    action.sa_handler = sigterm_handler;
    action.sa_flags = 0;
    /* Sin señales extra bloqueadas mientras corre el handler: es una
     * unica asignacion, no hay seccion critica que proteger. */
    if (sigemptyset(&action.sa_mask) == -1) {
        return -1;
    }

    if (sigaction(SIGTERM, &action, NULL) == -1) {
        return -1;
    }

    sigset_t block_set;
    if (sigemptyset(&block_set) == -1 || sigaddset(&block_set, SIGTERM) == -1) {
        return -1;
    }

    /* Guarda la mascara previa (con SIGTERM desbloqueada) en
     * *pselect_mask: es la que hay que pasarle a pselect para que la
     * señal solo pueda llegar mientras espera ahi adentro. */
    return sigprocmask(SIG_BLOCK, &block_set, pselect_mask);
}

bool signals_got_sigterm(void) {
    return got_sigterm != 0;
}
