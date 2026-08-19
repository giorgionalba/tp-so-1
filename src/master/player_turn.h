#ifndef PLAYER_TURN_H
#define PLAYER_TURN_H

#include "chompchamps.h"

/*
 * Libera player_turn[player_id], habilitando a ese jugador a enviar su
 * proxima solicitud de movimiento. Debe llamarse exactamente una vez por
 * cada solicitud recibida de ese jugador, sea valida o invalida: el
 * jugador queda bloqueado en su propio sem_wait(player_turn[id]) desde
 * que envio la solicitud hasta que esto ocurre.
 *
 * Importante: esto NO es una señal de "es tu turno" en el sentido de la
 * politica round-robin del juego (decidir, entre los jugadores con
 * solicitudes pendientes, a cual atender primero es responsabilidad de
 * quien orquesta la atencion de jugadores, no de esta funcion). Es
 * unicamente el mecanismo que le garantiza a un jugador tener a lo sumo
 * una solicitud sin procesar a la vez.
 *
 * Devuelve 0 en exito, -1 y errno si sem_post falla.
 */
int player_turn_release(GameSync *sync, unsigned char player_id);

#endif
