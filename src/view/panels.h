#ifndef PANELS_H
#define PANELS_H

#include "chompchamps.h"

#include <ncurses.h>

#define PANEL_BORDER 1

#define HEADER_HEIGHT 3
#define STATUS_HEIGHT 3

void panel_draw_header(WINDOW *win);
void panel_draw_board(WINDOW *win, const GameState *state);
void panel_draw_scoreboard(WINDOW *win, const GameState *state);
void panel_draw_status(WINDOW *win, const GameState *state, bool show_exit_hint);

int panel_board_width(const GameState *state);
int panel_board_height(const GameState *state);
int panel_scoreboard_min_width(void);
int panel_scoreboard_min_height(const GameState *state);

#endif
