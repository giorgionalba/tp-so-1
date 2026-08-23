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

/*
 * Color de texto de la paleta de 256 colores. Se usa esta paleta y no los 8
 * colores basicos porque estos ultimos no alcanzan para 9 jugadores: obligan
 * a repetir tonos (verde y verde brillante para dos jugadores distintos) y no
 * dejan margen para diferenciar el cuerpo de la cabeza dentro de un mismo
 * color. Tampoco se usa color de 24 bits, que muchas terminales no
 * interpretan y dejarian los codigos crudos en pantalla.
 */
#define ANSI_FG_256 "\x1b[38;5;%um"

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
 * Bloque solido de BOARD_CELL_WIDTH columnas: llena la celda por completo,
 * que es lo que hace que celdas contiguas formen un trazo continuo. Cuerpo
 * y cabeza usan el mismo glyph y se distinguen por color (ver
 * PLAYER_PALETTE), no por forma: si la cabeza usara un glyph mas chico, el
 * trazo quedaria interrumpido justo en la punta, que es donde mas se mira.
 */
#define GLYPH_CELL "██"

/*
 * Dos tonos del mismo color por jugador (hasta MAX_PLAYERS): uno apagado
 * para el territorio ya capturado y uno intenso para la posicion actual,
 * de modo que la cabeza se despegue del cuerpo sin cambiar de forma.
 *
 * Los 9 tonos intensos son colores distintos entre si y no variantes de
 * uno mismo, que es lo que pasaba con los 8 colores basicos: dos jugadores
 * terminaban en verde y verde brillante y no habia forma de diferenciarlos.
 * Se evitan negro y blanco a proposito, que se confunden con el fondo o el
 * texto segun el tema de la terminal.
 */
typedef struct {
    unsigned char body;
    unsigned char head;
} PlayerPalette;

static const PlayerPalette PLAYER_PALETTE[MAX_PLAYERS] = {
    {124, 203}, /* rojo */
    {28, 83},   /* verde */
    {136, 227}, /* amarillo */
    {25, 75},   /* azul */
    {91, 177},  /* violeta */
    {31, 51},   /* turquesa */
    {130, 214}, /* naranja */
    {127, 200}, /* rosa */
    {106, 154}, /* lima */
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
    const PlayerPalette *palette = &PLAYER_PALETTE[owner_id];

    printf(ANSI_FG_256 GLYPH_CELL ANSI_RESET, is_head ? palette->head : palette->body);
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
    /* Se usa el tono intenso, no el del cuerpo: sobre texto el apagado
     * queda demasiado oscuro para leerse comodo. Es el mismo color, asi que
     * la asociacion con el trazo del tablero se mantiene. */
    if (color_enabled()) {
        printf(ANSI_FG_256, PLAYER_PALETTE[id].head);
    }
    const char *reset = color_enabled() ? ANSI_RESET : "";

    printf("%-*u %-*s %*u %*hu %*hu %*u %*u %*s%s\n", COL_ID_WIDTH, id, COL_NAME_WIDTH, player->name,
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
