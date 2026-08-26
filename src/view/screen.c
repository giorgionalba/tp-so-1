#include "screen.h"

#include "colors.h"
#include "panels.h"

#include <ncurses.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * Tipo de terminal que se asume cuando el entorno no declara uno usable.
 * El contenedor de la catedra suele arrancar sin TERM, y sin el ncurses no
 * sabe que secuencias mandar y falla al inicializarse.
 */
#define FALLBACK_TERM "xterm-256color"

/*
 * Las cuatro ventanas del layout. La pantalla se divide en una barra de
 * titulo arriba, una de estado abajo, y entre las dos el tablero a la
 * izquierda y el marcador a la derecha:
 *
 *   +--------------------------------------+
 *   |             CHOMPCHAMPS              |  header
 *   +----------------+---------------------+
 *   | TABLERO 10x10  | MARCADOR            |
 *   |                |                     |  board + scoreboard
 *   +----------------+---------------------+
 *   | EN JUEGO          movimientos: 42    |  status
 *   +--------------------------------------+
 *
 * Van en un arreglo y no en campos con nombre porque casi todo lo que se
 * les hace (borrarlas, volcarlas, liberarlas) es igual para las cuatro y
 * sale en un loop; lo unico especifico de cada una es que se dibuja adentro.
 */
typedef enum {
    PANEL_HEADER,
    PANEL_BOARD,
    PANEL_SCOREBOARD,
    PANEL_STATUS,
    PANEL_COUNT
} PanelId;

static WINDOW *panels[PANEL_COUNT];

/* Si ncurses esta activo. Con false, la vista no dibuja nada (ver screen_open). */
static bool curses_active = false;

/* Si el layout entra en la terminal. Con false se muestra el tamaño que falta. */
static bool layout_fits = false;

/* Si hay alguien del otro lado que pueda apretar una tecla al terminar. */
static bool interactive = false;

/* Tamaño minimo de terminal que necesita el layout, para poder pedirlo. */
static int required_rows = 0;
static int required_cols = 0;

/*
 * ncurses lee de TERM que sabe hacer la terminal. Si no esta definido (o
 * dice que no se sabe) initscr() aborta el proceso, asi que se completa con
 * un tipo razonable antes de arrancar.
 */
static void ensure_term_is_set(void) {
    const char *term = getenv("TERM");

    if (term == NULL || term[0] == '\0' || strcmp(term, "unknown") == 0) {
        setenv("TERM", FALLBACK_TERM, 1);
    }
}

/*
 * Calcula el tamaño de terminal que hace falta para dibujar la partida y lo
 * deja en required_rows/required_cols. El ancho lo fija el tablero mas la
 * tabla del marcador, y el alto el mas alto de los dos paneles mas las dos
 * barras.
 */
static void measure_layout(const GameState *state) {
    int board_h = board_panel_height(state);
    int scoreboard_h = scoreboard_min_height(state);
    int content_h = board_h > scoreboard_h ? board_h : scoreboard_h;

    required_rows = HEADER_HEIGHT + content_h + STATUS_HEIGHT;
    required_cols = board_panel_width(state) + scoreboard_min_width();
}

/*
 * Crea las cuatro ventanas del layout. Cada panel se dimensiona con lo que
 * necesita su contenido, salvo el marcador, que se estira hasta el borde
 * derecho de la terminal.
 *
 * Devuelve true si entraron todas, false si la terminal es demasiado chica
 * o alguna ventana no se pudo crear.
 */
static bool create_panels(const GameState *state) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    if (rows < required_rows || cols < required_cols) {
        return false;
    }

    int board_w = board_panel_width(state);

    panels[PANEL_HEADER] = newwin(HEADER_HEIGHT, cols, 0, 0);
    panels[PANEL_BOARD] = newwin(board_panel_height(state), board_w, HEADER_HEIGHT, 0);
    panels[PANEL_SCOREBOARD] =
        newwin(scoreboard_min_height(state), cols - board_w, HEADER_HEIGHT, board_w);
    panels[PANEL_STATUS] = newwin(STATUS_HEIGHT, cols, rows - STATUS_HEIGHT, 0);

    for (int id = 0; id < PANEL_COUNT; id++) {
        if (panels[id] == NULL) {
            return false;
        }
    }

    return true;
}

int screen_open(const GameState *state) {
    if (!isatty(STDOUT_FILENO)) {
        return 0;
    }

    ensure_term_is_set();
    if (initscr() == NULL) {
        return -1;
    }
    curses_active = true;
    interactive = isatty(STDIN_FILENO);

    cbreak();               /* cada tecla llega al toque, sin esperar el enter */
    noecho();               /* no se imprime lo que se teclea encima del tablero */
    curs_set(0);            /* el cursor no aporta nada y molesta parpadeando */
    keypad(stdscr, TRUE);   /* las teclas especiales llegan como un solo codigo */
    colors_init();

    /* Deja la terminal limpia antes del primer frame: lo que hubiera de
     * antes no tiene nada que ver con el tablero. */
    clear();
    refresh();

    measure_layout(state);
    layout_fits = create_panels(state);
    return 0;
}

/*
 * Reemplaza el layout por un pedido de agrandar la terminal. Es lo unico
 * que se puede hacer si el tablero no entra: dibujarlo igual lo cortaria a
 * la mitad sin avisar por que.
 */
static void draw_terminal_too_small(void) {
    int rows, cols;
    getmaxyx(stdscr, rows, cols);

    erase();
    attr_t style = ui_attr(UI_ALERT);
    wattron(stdscr, style);
    mvprintw(0, 0, "Terminal demasiado chica");
    wattroff(stdscr, style);
    mvprintw(1, 0, "Hacen falta %d columnas x %d filas (hay %d x %d)", required_cols, required_rows,
             cols, rows);
    refresh();
}

void screen_draw(const GameState *state) {
    if (!curses_active) {
        return;
    }
    if (!layout_fits) {
        draw_terminal_too_small();
        return;
    }

    for (int id = 0; id < PANEL_COUNT; id++) {
        werase(panels[id]);
    }

    panel_draw_header(panels[PANEL_HEADER]);
    panel_draw_board(panels[PANEL_BOARD], state);
    panel_draw_scoreboard(panels[PANEL_SCOREBOARD], state);
    panel_draw_status(panels[PANEL_STATUS], state, interactive);

    /* Los cuatro paneles se acumulan y recien despues se vuelcan a la
     * pantalla, para que el frame aparezca completo de una sola vez y no
     * panel por panel. */
    for (int id = 0; id < PANEL_COUNT; id++) {
        wnoutrefresh(panels[id]);
    }
    doupdate();
}

void screen_wait_for_key(void) {
    if (!curses_active || !interactive) {
        return;
    }

    /* Se descarta lo que se haya tecleado durante la partida: si no, una
     * tecla apretada de casualidad cerraria la vista sin que se llegue a
     * ver el resultado. */
    flushinp();
    getch();
}

void screen_close(void) {
    if (!curses_active) {
        return;
    }

    /* El NULL se chequea porque create_panels puede haber fallado a medias. */
    for (int id = 0; id < PANEL_COUNT; id++) {
        if (panels[id] != NULL) {
            delwin(panels[id]);
            panels[id] = NULL;
        }
    }
    endwin();
    curses_active = false;
}
