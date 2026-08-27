#ifndef PLAYER_LOOP_H
#define PLAYER_LOOP_H

#include "chompchamps.h"

/*
 * Loop principal del jugador `id`: espera su turno de envio
 * (sem_wait sobre player_turn[id]), lee el estado de forma sincronizada
 * (protocolo lector, ver state_read_lock/state_read_unlock) para decidir
 * un movimiento (ver strategy_decide_move), y lo envia al master por
 * stdout -que el master redirigio a su pipe al crearlo, ver
 * players_spawn-. stdout no debe usarse para nada mas: es el unico canal
 * de comunicacion con el master.
 *
 * Se repite hasta que el estado leido tenga game_over en true, o hasta
 * que el jugador detecte que esta bloqueado (ninguna de las 8
 * direcciones es valida). En ambos casos corta el loop sin mandar mas
 * solicitudes; el cierre del proceso al retornar de main (y con el, de
 * su extremo de escritura del pipe) es lo que le permite al master
 * detectar a un jugador bloqueado via EOF.
 *
 * Devuelve 0 si el loop termino normalmente (juego terminado o jugador
 * bloqueado), -1 y errno si algun sem_wait/sem_post/write falla.
 */
int player_run(GameState *state, GameSync *sync, unsigned char id);

#endif
