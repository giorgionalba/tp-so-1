#include "render.h"

#include <stdio.h>

/* Ancho de columna usado para imprimir cada celda del tablero. */
#define BOARD_CELL_WIDTH 4

/*
 * Anchos de columna de la tabla de jugadores. Se usan tanto para el header
 * como para cada fila (via %*s / %*u) para que ambos queden alineados sin
 * duplicar el numero en dos printf distintos.
 */
#define COL_ID_WIDTH 4
#define COL_NAME_WIDTH 16
#define COL_SCORE_WIDTH 8
#define COL_COORD_WIDTH 6
#define COL_MOVES_WIDTH 9
#define COL_BLOCKED_WIDTH 9

static void render_board(const GameState *state) {
    printf("Tablero (%hux%hu):\n", state->width, state->height);
    for (unsigned short y = 0; y < state->height; y++) {
        for (unsigned short x = 0; x < state->width; x++) {
            size_t idx = (size_t)y * state->width + x;
            printf("%*d", BOARD_CELL_WIDTH, state->board[idx]);
        }
        printf("\n");
    }
}

static void render_players(const GameState *state) {
    printf("Jugadores (%u):\n", state->player_count);
    printf("%-*s %-*s %*s %*s %*s %*s %*s %*s\n", COL_ID_WIDTH, "id", COL_NAME_WIDTH, "nombre",
           COL_SCORE_WIDTH, "puntaje", COL_COORD_WIDTH, "x", COL_COORD_WIDTH, "y",
           COL_MOVES_WIDTH, "validos", COL_MOVES_WIDTH, "invalidos", COL_BLOCKED_WIDTH,
           "bloqueado");
    for (unsigned char i = 0; i < state->player_count; i++) {
        const Player *player = &state->players[i];
        printf("%-*u %-*s %*u %*hu %*hu %*u %*u %*s\n", COL_ID_WIDTH, i, COL_NAME_WIDTH,
               player->name, COL_SCORE_WIDTH, player->score, COL_COORD_WIDTH, player->x,
               COL_COORD_WIDTH, player->y, COL_MOVES_WIDTH, player->valid_moves, COL_MOVES_WIDTH,
               player->invalid_moves, COL_BLOCKED_WIDTH, player->blocked ? "si" : "no");
    }
}

void view_render(const GameState *state) {
    printf("=== estado del juego (%s%s) ===\n", state->game_over ? "terminado" : "en curso",
           state->paused ? ", pausado" : "");
    render_players(state);
    render_board(state);
    printf("\n");
}
