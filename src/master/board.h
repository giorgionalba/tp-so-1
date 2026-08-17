#ifndef BOARD_H
#define BOARD_H

#include "chompchamps.h"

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

#endif
