#include "render.h"

#include <stdio.h>
#include <unistd.h>

/* Ancho de columna usado para imprimir cada celda en el formato plano. */
#define PLAIN_CELL_WIDTH 4

/*
 * Ancho, en columnas de terminal, de una celda del tablero dibujada con
 * color. Un caracter de terminal mide aproximadamente el doble de alto que
 * de ancho, asi que 2x1 es la relacion que hace que la celda se vea
 * cuadrada. Igual de importante: los glyphs ocupan la celda entera, sin
 * espacios de separacion, de modo que dos celdas contiguas quedan pegadas y
 * un recorrido se lee como un trazo continuo. Con celdas mas anchas quedaban
 * huecos entre una celda y la siguiente, y los movimientos en diagonal, que
 * solo comparten un vertice, se veian como manchas sueltas.
 */
#define BOARD_CELL_WIDTH 2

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

#define ANSI_RESET "\x1b[0m"
#define ANSI_BOLD "\x1b[1m"

/*
 * Cursor al origen y borrado desde ahi hasta el final de la pantalla. Con
 * estas dos secuencias cada frame se dibuja encima del anterior en vez de
 * apilarse: el tablero queda quieto y se ve cambiar, en lugar de scrollear
 * un tablero nuevo por cada movimiento. Se pierde el historial en el
 * scrollback, que para una vista de juego es lo esperable; si hace falta,
 * la salida redirigida sigue siendo el formato plano y apilado.
 */
#define ANSI_CURSOR_HOME "\x1b[H"
#define ANSI_ERASE_BELOW "\x1b[J"

/*
 * Bloque solido: celda de territorio ya capturado por un jugador (cuerpo
 * de su "snake"). Bloque sombreado, ademas en negrita: su posicion actual
 * (cabeza), para que se distinga del resto del cuerpo de un vistazo.
 *
 * Ambos miden BOARD_CELL_WIDTH columnas para llenar la celda por completo.
 * Si la cabeza ocupara menos, el trazo quedaria interrumpido justo en la
 * punta, que es donde mas se mira.
 */
#define GLYPH_BODY "██"
#define GLYPH_HEAD "▓▓"

/*
 * Un color ANSI por jugador (hasta MAX_PLAYERS). Se evitan negro y blanco
 * a proposito -- se confunden con el fondo o el texto segun el tema de la
 * terminal -- y se completa con variantes brillantes para tener 9 colores
 * bien distinguibles entre si.
 */
static const char *const PLAYER_COLORS[MAX_PLAYERS] = {
    "\x1b[31m", "\x1b[32m", "\x1b[33m", "\x1b[34m", "\x1b[35m", "\x1b[36m", "\x1b[91m", "\x1b[92m", "\x1b[94m",
};

/*
 * Indica si conviene emitir codigos ANSI: solo si stdout es una terminal.
 * Si la salida esta redirigida a un archivo o un pipe (por ejemplo, para
 * comparar el output contra el master de referencia), los codigos de
 * escape ensuciarian el resultado en vez de interpretarse como color, asi
 * que en ese caso se cae al formato numerico plano de siempre.
 *
 * isatty() no cambia durante la vida del proceso, asi que el resultado se
 * cachea: evita repetir la syscall en cada render (una vez por cambio de
 * estado del juego).
 */
static bool color_enabled(void) {
    static int cached = -1; /* -1 = sin calcular, 0 = no, 1 = si */
    if (cached == -1) {
        cached = isatty(STDOUT_FILENO) ? 1 : 0;
    }
    return cached == 1;
}

/*
 * Imprime una celda del tablero. Sin color (ver color_enabled), reproduce
 * exactamente el formato numerico anterior: la recompensa si esta libre,
 * o -id si esta capturada. Con color, una celda libre sigue mostrando su
 * recompensa, pero una capturada se dibuja como el "cuerpo" o la
 * "cabeza" (ver GLYPH_BODY/GLYPH_HEAD) del jugador dueño, en su color.
 */
static void render_cell(const GameState *state, unsigned short x, unsigned short y) {
    size_t idx = (size_t)y * state->width + x;
    signed char cell = state->board[idx];

    if (!color_enabled()) {
        printf("%*d", PLAIN_CELL_WIDTH, cell);
        return;
    }

    /* La recompensa ocupa un unico caracter visible, asi que el padding de
     * %*d completa el ancho de la celda. Con los glyphs de un jugador no se
     * puede hacer lo mismo: printf contaria los codigos ANSI como ancho
     * visible y romperia la alineacion, por eso esos glyphs ya vienen con
     * el ancho exacto de la celda. */
    if (cell >= CELL_REWARD_MIN) {
        printf("%*d", BOARD_CELL_WIDTH, cell);
        return;
    }

    /* El tablero lo escribe el master en memoria compartida, asi que el
     * valor se valida antes de usarlo como indice en vez de confiar en que
     * siempre este en rango. Fuera de rango se cae al formato numerico, que
     * deja el valor a la vista en lugar de leer fuera de los arreglos. */
    unsigned char owner_id = (unsigned char)(-cell);
    if (owner_id >= MAX_PLAYERS) {
        printf("%*d", BOARD_CELL_WIDTH, cell);
        return;
    }

    const Player *owner = &state->players[owner_id];
    bool is_head = (owner->x == x && owner->y == y);

    printf("%s%s%s%s", is_head ? ANSI_BOLD : "", PLAYER_COLORS[owner_id], is_head ? GLYPH_HEAD : GLYPH_BODY,
           ANSI_RESET);
}

static void render_board(const GameState *state) {
    printf("Tablero (%hux%hu):\n", state->width, state->height);
    for (unsigned short y = 0; y < state->height; y++) {
        for (unsigned short x = 0; x < state->width; x++) {
            render_cell(state, x, y);
        }
        printf("\n");
    }
}

/*
 * Imprime una fila de la tabla de jugadores, coloreada con el mismo color
 * que su "snake" en el tablero (ver render_cell) cuando hay color
 * disponible, para poder identificar de un vistazo a que jugador
 * corresponde cada trazo del tablero.
 */
static void render_player_row(unsigned char id, const Player *player) {
    const char *color = color_enabled() ? PLAYER_COLORS[id] : "";
    const char *reset = color_enabled() ? ANSI_RESET : "";

    printf("%s%-*u %-*s %*u %*hu %*hu %*u %*u %*s%s\n", color, COL_ID_WIDTH, id, COL_NAME_WIDTH, player->name,
           COL_SCORE_WIDTH, player->score, COL_COORD_WIDTH, player->x, COL_COORD_WIDTH, player->y,
           COL_MOVES_WIDTH, player->valid_moves, COL_MOVES_WIDTH, player->invalid_moves, COL_BLOCKED_WIDTH,
           player->blocked ? "si" : "no", reset);
}

static void render_players(const GameState *state) {
    printf("Jugadores (%u):\n", state->player_count);
    printf("%-*s %-*s %*s %*s %*s %*s %*s %*s\n", COL_ID_WIDTH, "id", COL_NAME_WIDTH, "nombre",
           COL_SCORE_WIDTH, "puntaje", COL_COORD_WIDTH, "x", COL_COORD_WIDTH, "y",
           COL_MOVES_WIDTH, "validos", COL_MOVES_WIDTH, "invalidos", COL_BLOCKED_WIDTH,
           "bloqueado");
    for (unsigned char i = 0; i < state->player_count; i++) {
        render_player_row(i, &state->players[i]);
    }
}

void view_render(const GameState *state) {
    if (color_enabled()) {
        fputs(ANSI_CURSOR_HOME ANSI_ERASE_BELOW, stdout);
    }

    printf("=== estado del juego (%s%s) ===\n", state->game_over ? "terminado" : "en curso",
           state->paused ? ", pausado" : "");
    render_players(state);
    render_board(state);
    printf("\n");

    /* El frame tiene que estar efectivamente escrito antes de que el
     * llamador le avise al master que termino de imprimir. Contra una
     * terminal stdout es line buffered y se vacia solo, pero redirigido a un
     * archivo o un pipe pasa a block buffering: sin este flush se estaria
     * señalizando "ya imprimi" con el tablero todavia en el buffer. */
    fflush(stdout);
}
