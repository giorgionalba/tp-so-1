#ifndef SIGNALS_H
#define SIGNALS_H

#include <signal.h>
#include <stdbool.h>

/*
 * Instala el handler de SIGTERM y bloquea la señal, dejando en
 * *pselect_mask la mascara de señales previa (es decir, con SIGTERM
 * desbloqueada) para pasarsela a pselect.
 *
 * Ese par bloquear-aca / desbloquear-solo-dentro-de-pselect es lo que
 * evita la carrera clasica: si SIGTERM llegara entre el chequeo de
 * signals_got_sigterm() y el pselect, con la señal bloqueada queda
 * pendiente y el kernel la entrega recien al entrar a pselect (que la
 * desenmascara atomicamente), interrumpiendolo con EINTR. Sin esto, esa
 * señal se perderia y el master seguiria bloqueado indefinidamente.
 *
 * Debe llamarse despues de crear los procesos hijos (players_spawn,
 * view_spawn): la mascara de señales se hereda por fork, y jugadores y
 * vista no deben arrancar con SIGTERM bloqueada, ya que no la manejan.
 *
 * Devuelve 0 en exito, -1 y errno si sigaction o sigprocmask fallan.
 */
int signals_setup_sigterm(sigset_t *pselect_mask);

/*
 * Indica si se recibio SIGTERM desde que se instalo el handler. El
 * handler no hace mas que marcar un flag (unica operacion segura dentro
 * de un manejador de señales); toda la reaccion real ocurre en el loop
 * principal, que consulta esta funcion.
 */
bool signals_got_sigterm(void);

#endif
