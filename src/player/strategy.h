#ifndef STRATEGY_H
#define STRATEGY_H

#include "chompchamps.h"

#include <stdbool.h>

/*
 * Decide el proximo movimiento del jugador `id` a partir de un GameState
 * ya leido (el llamador es responsable de tenerlo protegido con
 * state_read_lock/state_read_unlock mientras se ejecuta esta funcion, ya
 * que aca solo se lee, nunca se escribe).
 *
 * De las hasta 8 celdas adyacentes libres (ver MOVE_DX/MOVE_DY), elige la
 * de mayor recompensa; ante empate, la primera en sentido horario
 * arrancando desde "arriba" (direccion 0). No es necesariamente optima
 * -el enunciado no lo exige, el jugador solo debe decidir de forma
 * automatica- pero es determinista y evita mandarle al master
 * solicitudes invalidas cuando hay alguna opcion valida disponible.
 *
 * Devuelve true y setea *move (0-7) si encontro una celda adyacente
 * libre. Devuelve false si el jugador esta bloqueado: las 8 direcciones
 * caen fuera del tablero o sobre una celda ya capturada.
 */
bool strategy_decide_move(const GameState *state, unsigned char id, unsigned char *move);

#endif
