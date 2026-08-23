#ifndef RENDER_H
#define RENDER_H

#include "chompchamps.h"

/*
 * Imprime por stdout el estado actual del juego: dimensiones y flags del
 * tablero, la grilla de celdas (recompensa si es libre, dueño si esta
 * capturada) y los datos de cada jugador salvo su pid (no debe mostrarse
 * segun el enunciado).
 *
 * Si stdout es una terminal, el tablero se pinta con un color distinto
 * por jugador: su territorio capturado como "cuerpo" y su posicion actual
 * como "cabeza" (ver GLYPH_BODY/GLYPH_HEAD en render.c), a modo de
 * snake. Si stdout esta redirigida a un archivo o pipe, cae al formato
 * numerico plano de siempre (ver color_enabled en render.c).
 *
 * No realiza ninguna sincronizacion: el llamador es responsable de
 * garantizar que nadie mas modifique el estado mientras se imprime.
 */
void view_render(const GameState *state);

#endif
