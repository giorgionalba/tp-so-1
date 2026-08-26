#ifndef PANELS_H
#define PANELS_H

#include "chompchamps.h"

#include <ncurses.h>

/*
 * Grosor del marco que dibuja box(): una fila arriba y abajo, una columna a
 * cada lado. El contenido de un panel empieza corrido por este valor.
 */
#define PANEL_BORDER 1

/* Alto fijo de las barras de arriba y de abajo (marco + una fila de texto). */
#define HEADER_HEIGHT 3
#define STATUS_HEIGHT 3

/*
 * Cada panel dibuja su marco y su contenido dentro de la ventana que
 * recibe, sin saber donde esta ubicada: quien arma el layout es screen.c.
 * Ninguno hace refresh, para que un frame se pinte de una sola vez.
 */
void panel_draw_header(WINDOW *win);
void panel_draw_board(WINDOW *win, const GameState *state);
void panel_draw_scoreboard(WINDOW *win, const GameState *state);
void panel_draw_status(WINDOW *win, const GameState *state, bool show_exit_hint);

/*
 * Medidas que necesita el layout. Viven aca porque dependen de como dibuja
 * cada panel (ancho de celda, columnas de la tabla), no de la terminal.
 */
int board_panel_width(const GameState *state);
int board_panel_height(const GameState *state);
int scoreboard_min_width(void);
int scoreboard_min_height(const GameState *state);

#endif
