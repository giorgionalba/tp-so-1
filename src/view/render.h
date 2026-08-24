#ifndef RENDER_H
#define RENDER_H

#include "chompchamps.h"

/*
 * Imprime por stdout el estado actual del juego: dimensiones y flags del
 * tablero, la grilla de celdas (recompensa si es libre, dueño si esta
 * capturada) y los datos de cada jugador salvo su pid (no debe mostrarse
 * segun el enunciado).
 *
 * Si stdout es una terminal, el tablero se pinta a modo de snake, con un
 * color distinto por jugador y un tono mas intenso para su posicion
 * actual, y cada frame se redibuja en el lugar en vez de apilarse. Si
 * stdout esta redirigida a un archivo o pipe, cae al formato numerico
 * plano de siempre.
 *
 * No realiza ninguna sincronizacion: el llamador es responsable de
 * garantizar que nadie mas modifique el estado mientras se imprime.
 */
void view_render(const GameState *state);

#endif
