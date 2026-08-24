#include "signals.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h> /* NULL, para el tercer argumento de sigaction */
#include <unistd.h>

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
 * Extremo de escritura del self-pipe (ver signals.h), guardado en una
 * global porque los handlers no reciben parametros. Se deja en -1 hasta
 * que signals_setup lo inicializa.
 */
static int wakeup_write_fd = -1;

/*
 * Escribe un unico byte en wakeup_write_fd para que el fd de lectura
 * aparezca listo en el proximo pselect. write() de un byte es
 * async-signal-safe (ver signal-safety(7)); se ignora el resultado a
 * proposito -- el extremo de escritura es no bloqueante, asi que en el
 * peor caso (pipe lleno, algo que requeriria muchisimas señales sin
 * drenar) esta escritura puntual se pierde, pero ya hay bytes previos
 * pendientes que de todos modos van a despertar al loop principal.
 */
static void notify_wakeup(void) {
    unsigned char byte = 0;
    ssize_t written = write(wakeup_write_fd, &byte, 1);
    (void)written;
}

/*
 * Lo unico que hacen los handlers es marcar el flag/contador y despertar
 * el self-pipe: dentro de un manejador de señales solo se pueden invocar
 * funciones async-signal-safe (ver signal-safety(7)), asi que toda la
 * logica real -terminar el juego, alternar pausa, notificar a la vista,
 * tomar semaforos- ocurre en el loop principal, que consulta estos
 * valores via signals_got_sigterm()/signals_sigusr1_count() despues de
 * ver listo el fd que devuelve signals_setup.
 */
static void sigterm_handler(int signum) {
    (void)signum; /* el handler solo se instala para SIGTERM */
    got_sigterm = 1;
    notify_wakeup();
}

static void sigusr1_handler(int signum) {
    (void)signum; /* el handler solo se instala para SIGUSR1 */
    sigusr1_count++;
    notify_wakeup();
}

/*
 * Instala `handler` para `signum` sin señales extra bloqueadas mientras
 * corre (cada handler es una unica asignacion, no hay seccion critica
 * que proteger) y sin SA_RESTART -- una llamada bloqueante interrumpida
 * por esta señal debe devolver EINTR, no reintentarse sola, para que el
 * llamador pueda distinguir "me interrumpieron" de "no hay mas datos"
 * (ver sync.c y game_loop.c).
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

int signals_setup(int *signal_fd) {
    int pipe_fds[2];
    if (pipe(pipe_fds) == -1) {
        return -1;
    }

    /* El extremo de escritura no debe bloquearse nunca desde un handler
     * (ver notify_wakeup); el de lectura se deja bloqueante a proposito,
     * ya que solo se lee despues de que pselect lo marca listo. */
    int flags = fcntl(pipe_fds[1], F_GETFL, 0);
    if (flags == -1 || fcntl(pipe_fds[1], F_SETFL, flags | O_NONBLOCK) == -1) {
        int saved_errno = errno;
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        errno = saved_errno;
        return -1;
    }

    wakeup_write_fd = pipe_fds[1];

    if (install_handler(SIGTERM, sigterm_handler) == -1 || install_handler(SIGUSR1, sigusr1_handler) == -1) {
        int saved_errno = errno;
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        wakeup_write_fd = -1;
        errno = saved_errno;
        return -1;
    }

    *signal_fd = pipe_fds[0];
    return 0;
}

bool signals_got_sigterm(void) {
    return got_sigterm != 0;
}

unsigned long signals_sigusr1_count(void) {
    return (unsigned long)sigusr1_count;
}

int signals_drain(int signal_fd) {
    unsigned char buffer[64];
    for (;;) {
        ssize_t n = read(signal_fd, buffer, sizeof(buffer));
        if (n == -1) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return 0;
            }
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n < (ssize_t)sizeof(buffer)) {
            /* Lectura parcial: el pipe se quedo sin bytes en el medio de
             * esta lectura, no hace falta otra vuelta para confirmarlo. */
            return 0;
        }
    }
}

void signals_teardown(int signal_fd) {
    close(signal_fd);
    close(wakeup_write_fd);
    wakeup_write_fd = -1;
}
