#ifndef SIGNALS_H
#define SIGNALS_H

#include <signal.h>
#include <stdbool.h>

/*
 * Instala los handlers de SIGTERM (fin de juego) y SIGUSR1 (pausa) --
 * mecanismo tradicional de señales (sigaction(2)), tal como exige el
 * enunciado (no se permiten mecanismos alternativos como descriptores de
 * archivo). Cada handler unicamente marca un flag/contador -- unica
 * operacion segura dentro de un manejador de señales, ver
 * signal-safety(7) -- y toda la reaccion real ocurre en el loop
 * principal, que los consulta via signals_got_sigterm()/
 * signals_sigusr1_count().
 *
 * Ambas señales quedan desbloqueadas todo el tiempo, salvo en la breve
 * seccion critica alrededor de cada pselect (ver signals_block /
 * signals_unblock): es la unica parte del programa donde su recepcion
 * podria introducir una condicion de carrera (la clasica "la señal llega
 * justo entre que chequeo el flag y me bloqueo a esperar", ver
 * pselect(2)).
 *
 * Devuelve 0 en exito, -1 y errno si sigaction falla.
 */
int signals_setup(void);

/*
 * Indica si se recibio SIGTERM desde que se instalo el handler.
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
 * proyecto). No hay forma de evitarlo con señales estandar: el efecto
 * practico es que dos pausas/reanudaciones enviadas demasiado rapido,
 * sin observar el estado entre una y otra, pueden contarse como una sola
 * alternancia.
 */
unsigned long signals_sigusr1_count(void);

/*
 * Bloquea SIGTERM y SIGUSR1 y deja en *old_mask la mascara previa (con
 * ambas desbloqueadas). Marca el inicio de la seccion critica que rodea
 * a un pselect: se llama inmediatamente antes de chequear
 * signals_got_sigterm()/signals_sigusr1_count(), y *old_mask se le pasa
 * tal cual a pselect como su parametro sigmask. Eso es lo que evita la
 * carrera: si la señal llega entre el chequeo y el llamado a pselect,
 * con la señal ya bloqueada queda pendiente en vez de perderse, y
 * pselect la entrega atomicamente al desenmascararla para dormir.
 *
 * Devuelve 0 en exito, -1 y errno si sigprocmask falla.
 */
int signals_block(sigset_t *old_mask);

/*
 * Desbloquea SIGTERM y SIGUSR1, cerrando la seccion critica abierta por
 * signals_block(). Debe llamarse siempre apenas retorna el pselect
 * protegido, sin importar el resultado (EINTR, timeout o un fd listo).
 *
 * Es este desbloqueo explicito -- no el que hace pselect por su cuenta
 * al restaurar la mascara bloqueada antes de retornar -- el que le da a
 * una señal que quedo pendiente sin entregarse la oportunidad de
 * hacerlo: si algun fd ya estaba listo, pselect puede resolver por una
 * via rapida sin llegar a dormirse, y en ese caso no vuelve a evaluar
 * señales pendientes antes de devolver el control (se comprobo
 * empiricamente: una señal enviada mientras esta bloqueada, con el fd ya
 * listo, no interrumpe ese pselect). POSIX si garantiza que
 * sigprocmask() entrega al menos una señal pendiente que queda
 * desbloqueada antes de que la propia llamada retorne -- por eso alcanza
 * con este desbloqueo explicito para no perderla.
 *
 * Devuelve 0 en exito, -1 y errno si sigprocmask falla.
 */
int signals_unblock(void);

#endif
