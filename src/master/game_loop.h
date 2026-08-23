#ifndef GAME_LOOP_H
#define GAME_LOOP_H

#include "chompchamps.h"
#include "pipes.h"

#include <stdbool.h>

/*
 * Loop principal de atencion de jugadores: espera solicitudes de
 * movimiento en los pipes de los jugadores no bloqueados via pselect, y
 * las atiende en politica round-robin -- una unica solicitud por
 * jugador por vuelta, retomando siempre desde el siguiente al ultimo
 * atendido, nunca reiniciando el barrido desde el jugador 0, para no
 * introducir un sesgo sistematico hacia ninguno.
 *
 * Por cada solicitud recibida:
 *   - la valida y aplica sobre el tablero (board_apply_move) bajo
 *     state_writer_lock/unlock, para que ningun jugador la vea a medio
 *     escribir,
 *   - libera player_turn[id] (player_turn_release), habilitando la
 *     proxima solicitud de ese jugador,
 *   - si has_view es true, notifica el cambio a la vista y espera a que
 *     termine de imprimir (view_sync).
 *
 * Un EOF en el pipe de un jugador (proceso jugador terminado) se
 * registra marcando state->players[id].blocked.
 *
 * El loop retorna por cualquiera de estos dos motivos:
 *   - todos los jugadores quedan bloqueados -- que en este protocolo
 *     equivale a que ninguno puede moverse, ya que cada jugador cierra
 *     su pipe apenas se queda sin movimientos validos (ver
 *     player/loop.c);
 *   - se recibe SIGTERM (ver signals.h), que se instala y maneja desde
 *     aca adentro.
 * En ambos casos la finalizacion es identica, tal como pide el
 * enunciado: deja state->game_over en true y, si hay vista, le notifica
 * una ultima vez para que imprima el estado final y termine su propio
 * loop.
 *
 * Fuera de alcance de este loop (ver TODO en master/main.c): manejo de
 * SIGUSR1 (pausa) y el timeout de inactividad (-t).
 *
 * Devuelve 0 en exito, -1 y errno si pselect, read, state_writer_lock/
 * unlock, player_turn_release, view_sync o la instalacion del handler
 * de SIGTERM fallan.
 */
int game_loop_run(GameState *state, GameSync *sync, PlayerPipe pipes[], unsigned char player_count,
                   unsigned int delay_ms, bool has_view);

#endif
