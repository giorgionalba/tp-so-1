#include "signals.h"

#include <stddef.h> /* NULL, para el tercer argumento de sigaction */

/*
 * volatile sig_atomic_t es el unico tipo que el estandar garantiza que
 * se puede leer y escribir de forma atomica entre el handler y el flujo
 * normal del programa: volatile impide que el compilador cachee el valor
 * en un registro (el loop nunca veria el cambio hecho por el handler), y
 * sig_atomic_t garantiza que la escritura no se parta en varios accesos.
 *
 * sigusr1_count se incrementa en vez de solo marcarse en 1 para que el
 * loop principal pueda distinguir una vs. varias señales acumuladas
 * entre dos consultas (ver signals_sigusr1_count en el header). El
 * incremento en si no necesita proteccion adicional: el proceso es de un
 * unico hilo y, por default, el propio SIGUSR1 queda bloqueado mientras
 * su handler esta corriendo, asi que no hay dos ejecuciones de
 * sigusr1_handler solapadas que puedan pisarse.
 */
static volatile sig_atomic_t got_sigterm = 0;
static volatile sig_atomic_t sigusr1_count = 0;

/*
 * Conjunto {SIGTERM, SIGUSR1}, armado una unica vez en signals_setup y
 * reutilizado por signals_block/signals_unblock: son siempre las mismas
 * dos señales las que se bloquean/desbloquean en la seccion critica de
 * cada pselect (ver signals.h).
 */
static sigset_t critical_section_signals;

/*
 * Lo unico que hacen los handlers es marcar el flag/contador: dentro de
 * un manejador de señales solo se pueden invocar funciones
 * async-signal-safe (ver signal-safety(7)), asi que toda la logica real
 * -terminar el juego, alternar pausa, notificar a la vista, tomar
 * semaforos- ocurre en el loop principal, que consulta estos valores via
 * signals_got_sigterm()/signals_sigusr1_count().
 */
static void sigterm_handler(int signum) {
    (void)signum; /* el handler solo se instala para SIGTERM */
    got_sigterm = 1;
}

static void sigusr1_handler(int signum) {
    (void)signum; /* el handler solo se instala para SIGUSR1 */
    sigusr1_count++;
}

/*
 * Instala `handler` para `signum` sin señales extra bloqueadas mientras
 * corre (cada handler es una unica asignacion, no hay seccion critica
 * que proteger dentro del handler mismo) y sin SA_RESTART -- una llamada
 * bloqueante interrumpida por esta señal debe devolver EINTR, no
 * reintentarse sola, para que el llamador pueda reaccionar (ver sync.c y
 * game_loop.c).
 */
static int install_handler(int signum, void (*handler)(int)) {
    struct sigaction action;
    action.sa_handler = handler;
    action.sa_flags = 0;
    if (sigemptyset(&action.sa_mask) == -1) {
        return -1;
    }

    return sigaction(signum, &action, NULL);
}

int signals_setup(void) {
    if (install_handler(SIGTERM, sigterm_handler) == -1) {
        return -1;
    }
    if (install_handler(SIGUSR1, sigusr1_handler) == -1) {
        return -1;
    }

    if (sigemptyset(&critical_section_signals) == -1 ||
        sigaddset(&critical_section_signals, SIGTERM) == -1 ||
        sigaddset(&critical_section_signals, SIGUSR1) == -1) {
        return -1;
    }

    return 0;
}

bool signals_got_sigterm(void) {
    return got_sigterm != 0;
}

unsigned long signals_sigusr1_count(void) {
    return (unsigned long)sigusr1_count;
}

int signals_block(sigset_t *old_mask) {
    return sigprocmask(SIG_BLOCK, &critical_section_signals, old_mask);
}

int signals_unblock(void) {
    return sigprocmask(SIG_UNBLOCK, &critical_section_signals, NULL);
}
