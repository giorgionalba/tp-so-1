#ifndef LOOP_H
#define LOOP_H

#include "chompchamps.h"

/*
 * Loop principal de la vista: espera en view_notify a que el master
 * notifique un cambio de estado, imprime el estado (view_render) y avisa
 * al master por view_done que ya termino de imprimir. Se repite hasta que
 * el estado leido tenga game_over en true (la ultima notificacion del
 * master es siempre la del estado final).
 *
 * No hace falta ninguna otra sincronizacion sobre el estado: mientras el
 * master espera en view_done no vuelve a modificarlo, asi que la lectura
 * es segura entre el sem_wait y el sem_post.
 *
 * Devuelve 0 si el juego termino normalmente, -1 y errno si algun
 * sem_wait/sem_post falla.
 */
int view_run(GameState *state, GameSync *sync);

#endif
