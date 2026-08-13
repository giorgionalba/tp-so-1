#ifndef SYNC_H
#define SYNC_H

#include "chompchamps.h"

/*
 * Inicializa todos los semaforos de un GameSync ya mapeado, con los
 * valores indicados en el enunciado:
 *   view_notify=0, view_done=0, writer_mutex=1, state_mutex=1,
 *   readers_count_mutex=1, readers_count=0, player_turn[i]=1
 *
 * Debe llamarse una unica vez, desde el master, inmediatamente despues de
 * shm_create_sync() y antes de crear la vista o los jugadores (son ellos
 * quienes se conectan a semaforos ya inicializados, nunca los inicializan).
 *
 * Si falla la inicializacion de algun semaforo, destruye los que ya se
 * habian inicializado antes de devolver el error.
 *
 * Devuelve 0 en exito, -1 y errno en error.
 */
int sync_init(GameSync *sync);

/*
 * Destruye todos los semaforos de un GameSync. Debe llamarse solo desde el
 * master, una vez terminado el juego y despues de que la vista y los
 * jugadores hayan finalizado (nadie debe estar esperando en un semaforo
 * cuando se destruye).
 */
void sync_destroy(GameSync *sync);

#endif
