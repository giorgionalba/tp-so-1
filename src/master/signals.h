#ifndef SIGNALS_H
#define SIGNALS_H

#include <stdbool.h>

/*
 * Instala los handlers de SIGTERM (fin de juego) y SIGUSR1 (pausa), y
 * deja en *signal_fd el extremo de lectura de un pipe interno propio del
 * modulo -- el "self-pipe trick": ademas de marcar su flag/contador,
 * cada handler escribe un byte ahi (ver notify_wakeup en signals.c). El
 * llamador agrega *signal_fd al fd_set de cada pselect del loop
 * principal, junto con los pipes de los jugadores, y lo drena (ver
 * signals_drain) cada vez que aparece listo.
 *
 * Por que hace falta esto en vez de la tecnica mas simple de pselect
 * (desbloquear la señal solo durante la espera, via su parametro
 * sigmask): esa tecnica solo garantiza la entrega si pselect llega a
 * bloquearse de verdad. Si algun pipe de jugador ya tiene un byte
 * disponible -- el caso comun, porque el jugador responde casi al
 * instante -- pselect vuelve por una via rapida sin dormir, y una señal
 * que ya estaba pendiente en ese instante puede quedar sin entregarse
 * indefinidamente: se comprobo empiricamente (corriendo una partida real
 * contra este mismo master) que asi SIGTERM y SIGUSR1 pueden no llegar
 * nunca a pesar de estar "bien" instaladas. El self-pipe evita depender
 * de ese detalle interno del kernel: la entrega deja de ser "una señal
 * que hay que atrapar en el momento justo" y pasa a ser "hay un fd mas
 * que esta o no esta listo para leer", que es exactamente lo que pselect
 * ya sabe resolver de forma robusta.
 *
 * Como consecuencia, SIGTERM y SIGUSR1 quedan desbloqueadas todo el
 * tiempo (no solo durante pselect, como antes): cualquier otra llamada
 * bloqueante del master (sem_wait, read) puede ahora recibir EINTR de
 * verdad y debe tolerarlo en vez de tratarlo como error real (ver
 * sem_wait_retry en sync.c y el manejo de EINTR en
 * service_ready_players, game_loop.c).
 *
 * Debe llamarse despues de crear los procesos hijos (players_spawn,
 * view_spawn): ni el pipe interno ni los handlers deben heredarse, ya
 * que jugadores y vista no participan de este protocolo. Al crearse
 * recien aca, despues del fork de todos los hijos, ninguno hereda una
 * copia de *signal_fd ni del extremo de escritura.
 *
 * Devuelve 0 en exito, -1 y errno si pipe, fcntl o sigaction fallan.
 */
int signals_setup(int *signal_fd);

/*
 * Indica si se recibio SIGTERM desde que se instalo el handler. El
 * handler no hace mas que marcar un flag y despertar el self-pipe (unica
 * operacion seguras dentro de un manejador de señales); toda la reaccion
 * real ocurre en el loop principal, que consulta esta funcion.
 */
bool signals_got_sigterm(void);

/*
 * Cantidad total de SIGUSR1 recibidas desde que se instalo el handler.
 * Es un contador, no un flag, porque a diferencia de SIGTERM (que solo
 * necesita marcarse una vez) SIGUSR1 alterna pausa/reanudacion: el
 * llamador debe poder distinguir cuantas señales nuevas llegaron desde
 * su ultima consulta para saber si el numero de alternancias pendientes
 * es par (sin efecto neto) o impar (hay que togglear el estado), en vez
 * de asumir que cada consulta corresponde a una unica señal.
 *
 * Limitacion inherente a las señales estandar (no de tiempo real, ver
 * signal(7)): el kernel no encola una segunda SIGUSR1 si la primera
 * todavia esta pendiente de entregarse -- dos `kill -USR1` disparados
 * practicamente en simultaneo pueden coalescer en una sola entrega (se
 * comprobo empiricamente con un programa minimo, fuera de este
 * proyecto). No hay forma de evitarlo sin cambiar de señal a una de
 * tiempo real, algo fuera de alcance aca: el efecto practico es que dos
 * pausas/reanudaciones enviadas demasiado rapido, sin observar el estado
 * entre una y otra, pueden contarse como una sola alternancia.
 */
unsigned long signals_sigusr1_count(void);

/*
 * Vacia signal_fd (el fd devuelto por signals_setup) descartando los
 * bytes que haya. Debe llamarse cada vez que pselect lo marca listo,
 * antes de volver a esperar: si quedara algun byte sin leer, el fd
 * seguiria listo para siempre y pselect dejaria de bloquear de verdad
 * -- el mismo problema, en espiritu, de dejar sin leer el pipe de un
 * jugador que quedo bloqueado (ver game_loop.c).
 *
 * Devuelve 0 en exito, -1 y errno si read falla con algo distinto de
 * EAGAIN/EWOULDBLOCK (el caso esperado una vez que ya no quedan bytes,
 * dado que el extremo de escritura es no bloqueante).
 */
int signals_drain(int signal_fd);

/*
 * Cierra ambos extremos del self-pipe -- signal_fd (el que devolvio
 * signals_setup) y el de escritura, que se guarda internamente -- y deja
 * este ultimo en -1. Debe llamarse una unica vez, desde el master,
 * cuando el loop principal ya termino y no van a llegar mas señales
 * relevantes.
 */
void signals_teardown(int signal_fd);

#endif
