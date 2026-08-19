#ifndef RENDER_H
#define RENDER_H

#include "chompchamps.h"

/*
 * Imprime por stdout el estado actual del juego: dimensiones y flags del
 * tablero, la grilla de celdas (recompensa si es libre, dueño si esta
 * capturada) y los datos de cada jugador salvo su pid (no debe mostrarse
 * segun el enunciado).
 *
 * No realiza ninguna sincronizacion: el llamador es responsable de
 * garantizar que nadie mas modifique el estado mientras se imprime.
 */
void view_render(const GameState *state);

#endif
