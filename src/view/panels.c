// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "panels.h"

#include "colors.h"

#include <stdio.h>
#include <string.h>

#define BOARD_CELL_WIDTH 2
#define PANEL_TITLE_COL 2

#define COL_SWATCH_WIDTH 2
#define COL_ID_WIDTH 2
#define COL_NAME_WIDTH 10
#define COL_SCORE_WIDTH 5
#define COL_MOVES_WIDTH 4
#define COL_POSITION_WIDTH 8
#define COL_STATE_WIDTH 4
#define COL_GAP 1

#define SCOREBOARD_PAD 1
#define SCOREBOARD_SWATCH_COL (PANEL_BORDER + SCOREBOARD_PAD)
#define SCOREBOARD_TABLE_COL (SCOREBOARD_SWATCH_COL + COL_SWATCH_WIDTH + COL_GAP)

#define SCOREBOARD_HEADINGS_ROW PANEL_BORDER
#define SCOREBOARD_SEPARATOR_ROW (SCOREBOARD_HEADINGS_ROW + 1)
#define SCOREBOARD_FIRST_PLAYER_ROW (SCOREBOARD_SEPARATOR_ROW + 1)
#define SCOREBOARD_CHROME_HEIGHT (SCOREBOARD_FIRST_PLAYER_ROW + PANEL_BORDER)

#define BAR_TEXT_ROW PANEL_BORDER
#define BAR_TEXT_LEN 64

#define GAME_TITLE "CHOMPCHAMPS"
#define EXIT_HINT "[ una tecla para salir ]"

static void draw_frame(WINDOW *win) {
    attr_t border = ui_attr(UI_BORDER);

    wattron(win, border);
    box(win, 0, 0);
    wattroff(win, border);
}

static void draw_frame_title(WINDOW *win, const char *title) {
    attr_t style = ui_attr(UI_TITLE);

    wattron(win, style);
    mvwprintw(win, 0, PANEL_TITLE_COL, " %s ", title);
    wattroff(win, style);
}

typedef enum { BAR_LEFT, BAR_CENTER, BAR_RIGHT } BarAlign;

static void draw_bar_text(WINDOW *win, BarAlign align, attr_t style, const char *text) {
    int width = getmaxx(win);
    int len = (int)strlen(text);
    int col;

    switch (align) {
        case BAR_CENTER:
            col = (width - len) / 2;
            break;
        case BAR_RIGHT:
            col = width - len - PANEL_TITLE_COL;
            break;
        default:
            col = PANEL_TITLE_COL;
            break;
    }

    if (col < PANEL_BORDER) {
        col = PANEL_BORDER;
    }

    wattron(win, style);
    mvwprintw(win, BAR_TEXT_ROW, col, "%s", text);
    wattroff(win, style);
}

static unsigned char visible_player_count(const GameState *state) {
    return state->player_count > MAX_PLAYERS ? MAX_PLAYERS : state->player_count;
}

static int compare_players(const Player *a, const Player *b) {
    if (a->score != b->score) {
        return a->score > b->score ? -1 : 1;
    }
    if (a->valid_moves != b->valid_moves) {
        return a->valid_moves < b->valid_moves ? -1 : 1;
    }
    if (a->invalid_moves != b->invalid_moves) {
        return a->invalid_moves < b->invalid_moves ? -1 : 1;
    }
    return 0;
}

static void rank_players(const GameState *state, unsigned char count, unsigned char *ranking) {
    for (unsigned char id = 0; id < count; id++) {
        unsigned char position = id;

        while (position > 0 &&
               compare_players(&state->players[id], &state->players[ranking[position - 1]]) < 0) {
            ranking[position] = ranking[position - 1];
            position--;
        }
        ranking[position] = id;
    }
}

void panel_draw_header(WINDOW *win) {
    draw_frame(win);
    draw_bar_text(win, BAR_CENTER, ui_attr(UI_TITLE), GAME_TITLE);
}

static void draw_cell(WINDOW *win, const GameState *state, unsigned short x, unsigned short y) {
    int row = PANEL_BORDER + y;
    int col = PANEL_BORDER + x * BOARD_CELL_WIDTH;
    signed char cell = state->board[(size_t)y * state->width + x];

    if (cell >= CELL_REWARD_MIN) {
        attr_t style = ui_attr(UI_REWARD);
        wattron(win, style);
        mvwprintw(win, row, col, "%*d", BOARD_CELL_WIDTH, cell);
        wattroff(win, style);
        return;
    }

    unsigned char owner = (unsigned char)(-cell);
    if (owner >= MAX_PLAYERS) {
        attr_t style = ui_attr(UI_ALERT);
        wattron(win, style);
        mvwprintw(win, row, col, "%*s", BOARD_CELL_WIDTH, "?");
        wattroff(win, style);
        return;
    }

    const Player *player = &state->players[owner];
    bool is_head = (player->x == x && player->y == y);
    attr_t style = is_head ? player_head_attr(owner) : player_trail_attr(owner);

    wattron(win, style);
    if (is_head) {
        wattron(win, A_BOLD);
        mvwprintw(win, row, col, "%*u", BOARD_CELL_WIDTH, owner);
        wattroff(win, A_BOLD);
    } else {
        mvwprintw(win, row, col, "%*s", BOARD_CELL_WIDTH, "");
    }
    wattroff(win, style);
}

void panel_draw_board(WINDOW *win, const GameState *state) {
    char title[BAR_TEXT_LEN];
    snprintf(title, sizeof(title), "TABLERO %hux%hu", state->width, state->height);

    draw_frame(win);
    draw_frame_title(win, title);

    for (unsigned short y = 0; y < state->height; y++) {
        for (unsigned short x = 0; x < state->width; x++) {
            draw_cell(win, state, x, y);
        }
    }
}

static void draw_scoreboard_headings(WINDOW *win) {
    attr_t style = ui_attr(UI_HEADING);

    wattron(win, style);
    mvwprintw(win, SCOREBOARD_HEADINGS_ROW, SCOREBOARD_TABLE_COL,
              "%*s %-*s %*s %*s %*s %*s", COL_ID_WIDTH, "#",
              COL_NAME_WIDTH, "NOMBRE", COL_SCORE_WIDTH, "PTS", COL_MOVES_WIDTH, "VAL",
              COL_MOVES_WIDTH, "INV", COL_POSITION_WIDTH, "POS");
    wattroff(win, style);

    attr_t border = ui_attr(UI_BORDER);
    wattron(win, border);
    mvwhline(win, SCOREBOARD_SEPARATOR_ROW, PANEL_BORDER, ACS_HLINE,
             getmaxx(win) - 2 * PANEL_BORDER);
    wattroff(win, border);
}

static void draw_scoreboard_row(WINDOW *win, int row, unsigned char id, const Player *player) {
    char position[BAR_TEXT_LEN];
    snprintf(position, sizeof(position), "(%hu,%hu)", player->x, player->y);

    attr_t swatch = player_trail_attr(id);
    wattron(win, swatch);
    mvwprintw(win, row, SCOREBOARD_SWATCH_COL, "%*s", COL_SWATCH_WIDTH, "");
    wattroff(win, swatch);

    attr_t style = player->blocked ? ui_attr(UI_HINT) : player_label_attr(id);
    if (!player->blocked) {
        wattron(win, A_BOLD);
    }

    wattron(win, style);
    mvwprintw(win, row, SCOREBOARD_TABLE_COL,
              "%*u %-*.*s %*u %*u %*u %*s %-*s", COL_ID_WIDTH, id, COL_NAME_WIDTH, COL_NAME_WIDTH,
              player->name, COL_SCORE_WIDTH, player->score, COL_MOVES_WIDTH, player->valid_moves,
              COL_MOVES_WIDTH, player->invalid_moves, COL_POSITION_WIDTH, position, COL_STATE_WIDTH,
              player->blocked ? "BLOQ" : "");
    wattroff(win, style);
    if (!player->blocked) {
        wattroff(win, A_BOLD);
    }
}

void panel_draw_scoreboard(WINDOW *win, const GameState *state) {
    draw_frame(win);
    draw_frame_title(win, "MARCADOR");
    draw_scoreboard_headings(win);

    unsigned char count = visible_player_count(state);
    unsigned char ranking[MAX_PLAYERS];
    rank_players(state, count, ranking);

    for (unsigned char position = 0; position < count; position++) {
        unsigned char id = ranking[position];
        draw_scoreboard_row(win, SCOREBOARD_FIRST_PLAYER_ROW + position, id, &state->players[id]);
    }
}

static void format_outcome(const GameState *state, char *text, size_t size) {
    unsigned char count = visible_player_count(state);
    if (count == 0) {
        snprintf(text, size, "sin jugadores");
        return;
    }

    unsigned char ranking[MAX_PLAYERS];
    rank_players(state, count, ranking);

    const Player *best = &state->players[ranking[0]];
    bool tied = count > 1 && compare_players(best, &state->players[ranking[1]]) == 0;

    if (tied) {
        snprintf(text, size, "empate en %u puntos", best->score);
        return;
    }
    snprintf(text, size, "gana %.*s con %u puntos", PLAYER_NAME_LEN, best->name, best->score);
}

static unsigned int total_moves(const GameState *state) {
    unsigned int total = 0;
    for (unsigned char id = 0; id < visible_player_count(state); id++) {
        total += state->players[id].valid_moves;
    }
    return total;
}

void panel_draw_status(WINDOW *win, const GameState *state, bool show_exit_hint) {
    char text[BAR_TEXT_LEN];

    draw_frame(win);

    if (!state->game_over) {
        draw_bar_text(win, BAR_LEFT, ui_attr(UI_HEADING), state->paused ? "EN PAUSA" : "EN JUEGO");

        snprintf(text, sizeof(text), "movimientos: %u", total_moves(state));
        draw_bar_text(win, BAR_CENTER, ui_attr(UI_HINT), text);
        return;
    }

    draw_bar_text(win, BAR_LEFT, ui_attr(UI_ALERT), "TERMINADO");

    format_outcome(state, text, sizeof(text));
    draw_bar_text(win, BAR_CENTER, ui_attr(UI_WINNER), text);

    if (show_exit_hint) {
        draw_bar_text(win, BAR_RIGHT, ui_attr(UI_HINT), EXIT_HINT);
    }
}

int panel_board_width(const GameState *state) {
    return state->width * BOARD_CELL_WIDTH + 2 * PANEL_BORDER;
}

int panel_board_height(const GameState *state) {
    return state->height + 2 * PANEL_BORDER;
}

int panel_scoreboard_min_width(void) {
    int table = COL_ID_WIDTH + COL_GAP + COL_NAME_WIDTH + COL_GAP + COL_SCORE_WIDTH + COL_GAP +
                COL_MOVES_WIDTH + COL_GAP + COL_MOVES_WIDTH + COL_GAP + COL_POSITION_WIDTH +
                COL_GAP + COL_STATE_WIDTH;
    return SCOREBOARD_TABLE_COL + table + PANEL_BORDER;
}

int panel_scoreboard_min_height(const GameState *state) {
    return visible_player_count(state) + SCOREBOARD_CHROME_HEIGHT;
}
