#include "panels.h"

#include "colors.h"

#include <stdio.h>
#include <string.h>

/*
 * Ancho en columnas de una celda del tablero. Un caracter de terminal mide
 * aproximadamente el doble de alto que de ancho, asi que 2x1 es la relacion
 * que hace que la celda se vea cuadrada.
 */
#define BOARD_CELL_WIDTH 2

/* Columna del borde superior donde arranca el titulo de un panel. */
#define PANEL_TITLE_COL 2

/* Anchos de las columnas de la tabla del marcador. */
#define COL_SWATCH_WIDTH 2
#define COL_ID_WIDTH 2
#define COL_NAME_WIDTH 10
#define COL_SCORE_WIDTH 5
#define COL_MOVES_WIDTH 4
#define COL_POSITION_WIDTH 8
#define COL_STATE_WIDTH 4

/*
 * Separacion entre columnas de la tabla. Es el mismo espacio que llevan los
 * formatos de draw_scoreboard_headings y draw_scoreboard_row entre un %*s y
 * el siguiente: si cambia uno tiene que cambiar el otro, o el ancho minimo
 * que se calcula abajo dejaria de coincidir con lo que se dibuja.
 */
#define COL_GAP 1

/* Espacio entre el marco del marcador y el casillero de color. */
#define SCOREBOARD_PAD 1

/*
 * Columnas donde arrancan el casillero de color y la tabla de datos. Estan
 * aca y no escritas en cada mvwprintw porque las comparten los titulos y las
 * filas de jugador: si no fueran exactamente la misma, los titulos dejarian
 * de estar arriba de sus columnas.
 */
#define SCOREBOARD_SWATCH_COL (PANEL_BORDER + SCOREBOARD_PAD)
#define SCOREBOARD_TABLE_COL (SCOREBOARD_SWATCH_COL + COL_SWATCH_WIDTH + COL_GAP)

/* Filas del marcador que no son un jugador. */
#define SCOREBOARD_HEADINGS_ROW PANEL_BORDER
#define SCOREBOARD_SEPARATOR_ROW (SCOREBOARD_HEADINGS_ROW + 1)
#define SCOREBOARD_FIRST_PLAYER_ROW (SCOREBOARD_SEPARATOR_ROW + 1)
#define SCOREBOARD_CHROME_HEIGHT (SCOREBOARD_FIRST_PLAYER_ROW + PANEL_BORDER)

/* Unica fila que no es marco en las barras de arriba y de abajo. */
#define BAR_TEXT_ROW PANEL_BORDER

/* Buffer para textos cortos de una barra: "(x,y)", "gana fulano con N puntos". */
#define BAR_TEXT_LEN 64

#define GAME_TITLE "CHOMPCHAMPS"
#define EXIT_HINT "[ una tecla para salir ]"

/* Dibuja el marco del panel, que es lo que lo separa visualmente del resto. */
static void draw_frame(WINDOW *win) {
    attr_t border = ui_attr(UI_BORDER);

    wattron(win, border);
    box(win, 0, 0);
    wattroff(win, border);
}

/* Escribe el nombre del panel incrustado en su borde superior. */
static void draw_frame_title(WINDOW *win, const char *title) {
    attr_t style = ui_attr(UI_TITLE);

    wattron(win, style);
    mvwprintw(win, 0, PANEL_TITLE_COL, " %s ", title);
    wattroff(win, style);
}

/* Donde se ubica un texto dentro de la unica fila util de una barra. */
typedef enum { BAR_LEFT, BAR_CENTER, BAR_RIGHT } BarAlign;

/*
 * Escribe un texto en una barra con la alineacion pedida. La columna nunca
 * baja de PANEL_BORDER: un texto mas ancho que la barra se recorta contra el
 * borde derecho en vez de arrancar encima del marco (o, peor, en una columna
 * negativa, donde ncurses no dibujaria nada y el texto desapareceria sin
 * explicacion).
 */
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

/*
 * Cantidad de jugadores que se pueden dibujar. player_count lo escribe el
 * master en memoria compartida, asi que se acota antes de usarlo como
 * limite: players[] tiene MAX_PLAYERS entradas y un valor fuera de contrato
 * leeria fuera del arreglo.
 */
static unsigned char visible_player_count(const GameState *state) {
    return state->player_count > MAX_PLAYERS ? MAX_PLAYERS : state->player_count;
}

/*
 * Compara a dos jugadores con el mismo criterio con el que el enunciado
 * define al ganador: mas puntaje, y a igual puntaje menos movimientos
 * validos y despues menos invalidos. Devuelve un valor negativo si `a` va
 * antes que `b`, positivo si va despues, y cero si empatan en los tres.
 */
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

/*
 * Deja en `ranking` los ids de los `count` jugadores ordenados de mejor a
 * peor. Es un ordenamiento por insercion porque son a lo sumo MAX_PLAYERS
 * elementos: cualquier algoritmo mas elaborado seria mas codigo para leer
 * sin ninguna diferencia de tiempo.
 */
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

/*
 * Dibuja una celda del tablero: la recompensa si esta libre, o un bloque
 * del color de su dueño si esta capturada. Rastro y cabeza usan el mismo
 * bloque lleno y se distinguen por tono (ver colors.h); la cabeza ademas
 * lleva escrito el numero del jugador, que es lo que los diferencia en una
 * terminal sin colores suficientes.
 */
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

    /* El tablero lo escribe el master en memoria compartida, asi que el
     * valor se valida antes de usarlo como indice de jugador. Un id fuera de
     * rango se dibuja como celda desconocida en vez de leer fuera del
     * arreglo de jugadores. */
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
        /* La cabeza siempre va en negrita, tenga color o no: es un segundo
         * wattron encima del color en vez de combinarlos con | en colors.c,
         * que quedaba menos directo de leer. */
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

    /* El casillero de color es el mismo con el que se pinta el rastro del
     * jugador en el tablero: es lo que permite asociar una fila con un trazo. */
    attr_t swatch = player_trail_attr(id);
    wattron(win, swatch);
    mvwprintw(win, row, SCOREBOARD_SWATCH_COL, "%*s", COL_SWATCH_WIDTH, "");
    wattroff(win, swatch);

    /* Un jugador bloqueado ya no juega, asi que su fila se apaga en lugar de
     * seguir compitiendo por atencion con las de los que siguen vivos. Solo
     * un jugador activo va en negrita, asi que ese realce se prende aparte
     * con un segundo wattron en vez de combinarlo con | en colors.c. */
    attr_t style = player->blocked ? ui_attr(UI_HINT) : player_label_attr(id);
    if (!player->blocked) {
        wattron(win, A_BOLD);
    }

    /* El nombre va con precision (%-*.*s) y no solo con ancho: name[] lo
     * escribe el master en memoria compartida y, si llenara los
     * PLAYER_NAME_LEN bytes sin terminador, un %s se seguiria de largo
     * leyendo los campos que vienen atras. */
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

    /* Las filas se ordenan por puesto y no por id para que el marcador se
     * lea como una tabla de posiciones; el color y el numero de cada fila
     * siguen identificando al jugador aunque cambie de lugar. */
    unsigned char count = visible_player_count(state);
    unsigned char ranking[MAX_PLAYERS];
    rank_players(state, count, ranking);

    for (unsigned char position = 0; position < count; position++) {
        unsigned char id = ranking[position];
        draw_scoreboard_row(win, SCOREBOARD_FIRST_PLAYER_ROW + position, id, &state->players[id]);
    }
}

/*
 * Escribe en `text` como termino la partida: quien gano o si hubo empate,
 * con el mismo criterio de desempate que usa el master (compare_players).
 */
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

/* Suma de los movimientos validos, o sea la cantidad de turnos jugados. */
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

int board_panel_width(const GameState *state) {
    return state->width * BOARD_CELL_WIDTH + 2 * PANEL_BORDER;
}

int board_panel_height(const GameState *state) {
    return state->height + 2 * PANEL_BORDER;
}

int scoreboard_min_width(void) {
    /* Lo que mide la tabla propiamente dicha, sin el casillero de color: el
     * marcador arranca donde arranca la tabla y termina en su borde derecho. */
    int table = COL_ID_WIDTH + COL_GAP + COL_NAME_WIDTH + COL_GAP + COL_SCORE_WIDTH + COL_GAP +
                COL_MOVES_WIDTH + COL_GAP + COL_MOVES_WIDTH + COL_GAP + COL_POSITION_WIDTH +
                COL_GAP + COL_STATE_WIDTH;
    return SCOREBOARD_TABLE_COL + table + PANEL_BORDER;
}

int scoreboard_min_height(const GameState *state) {
    return visible_player_count(state) + SCOREBOARD_CHROME_HEIGHT;
}
