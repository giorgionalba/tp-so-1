#ifndef BOARD_H
#define BOARD_H

#include "chompchamps.h"

#include <stdbool.h>

/*
 * Genera las recompensas del tablero: cada celda queda con un valor en
 * [CELL_REWARD_MIN, CELL_REWARD_MAX], calculado a partir de `seed` (la
 * unica fuente de aleatoriedad del master). Usa un generador propio
 * (rand_r) en vez de rand()/srand() para no depender de un estado global
 * compartido con el resto del programa, y para que el resultado dependa
 * unicamente de la seed recibida.
 *
 * Requiere un GameState con width/height ya seteados (determinan el
 * tamano de board[]). Debe llamarse antes de board_place_players(), ya
 * que esta ultima pisa la recompensa de la celda inicial de cada jugador.
 */
void board_generate_rewards(GameState *state, unsigned int seed);

/*
 * Ubica a los primeros `player_count` jugadores de state->players en el
 * tablero. La posicion de cada uno depende unicamente de width, height y
 * player_count (nunca de la seed), para que la distribucion sea
 * reproducible sin importar -s: se parte el tablero en una grilla de
 * sectores del tamano mas parecido a un cuadrado posible dado el aspect
 * ratio del tablero, y se ubica a cada jugador en el centro de su sector,
 * ofreciendole a todos un margen de movimiento similar. No se busca
 * replicar el algoritmo del master de referencia (el enunciado no lo
 * exige), solo cumplir determinismo y equidad razonable.
 *
 * Marca la celda inicial de cada jugador como capturada por el mismo
 * (-id, sin recompensa) y setea player.x/y acorde. No hace nada si
 * player_count es 0.
 */
void board_place_players(GameState *state, unsigned char player_count);

/*
 * Valida y aplica el movimiento `dir` (ver MOVE_DX/MOVE_DY en
 * chompchamps.h) del jugador `id`. Es invalido si `dir` cae fuera de
 * [0, NUM_DIRECTIONS), si el destino queda fuera del tablero, o si la
 * celda destino ya esta capturada (valor < CELL_REWARD_MIN). En ese
 * caso no se modifica el tablero ni la posicion del jugador, solo se
 * incrementa su invalid_moves.
 *
 * Si es valido, mueve al jugador a la celda destino, suma su recompensa
 * al puntaje, marca la celda como capturada (-id) e incrementa
 * valid_moves.
 *
 * El caller debe tener tomado el lock de escritor (state_writer_lock,
 * ver sync.h) antes de invocarla, ya que modifica el GameState
 * compartido.
 *
 * Devuelve true si el movimiento fue valido, false si fue invalido.
 */
bool board_apply_move(GameState *state, unsigned char id, unsigned char dir);

#endif
