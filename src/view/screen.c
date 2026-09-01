#include "screen.h"

#include "colors.h"
#include "panels.h"

#include <ncurses.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define FALLBACK_TERM "xterm-256color"
#define COLOR_256_MARKER "256color"

typedef enum {
    PANEL_HEADER,
    PANEL_BOARD,
    PANEL_SCOREBOARD,
    PANEL_STATUS,
    PANEL_COUNT
} PanelId;

static WINDOW *panels[PANEL_COUNT];

static bool curses_active = false;
static bool layout_fits = false;
static bool interactive = false;

static int required_rows = 0;
static int required_cols = 0;

/* La paleta de jugadores necesita 256 colores. Docker deja TERM=xterm, que
 * declara solo 8, aunque el terminal de afuera soporte 256: con eso la vista
 * terminaria dibujando todos los jugadores iguales. Si la TERM no es de 256
 * colores se usa una que si lo sea. */
static void ensure_term_supports_palette(void) {
    const char *term = getenv("TERM");

    if (term == NULL || strstr(term, COLOR_256_MARKER) == NULL) {
        setenv("TERM", FALLBACK_TERM, 1);
    }
}

static void measure_layout(const GameState *state) {
    int board_h = board_panel_height(state);
    int scoreboard_h = scoreboard_min_height(state);
    int content_h = board_h > scoreboard_h ? board_h : scoreboard_h;

    required_rows = HEADER_HEIGHT + content_h + STATUS_HEIGHT;
    required_cols = board_panel_width(state) + scoreboard_min_width();
}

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

    ensure_term_supports_palette();
    if (initscr() == NULL) {
        return -1;
    }
    curses_active = true;
    interactive = isatty(STDIN_FILENO);

    cbreak();
    noecho();
    curs_set(0);
    keypad(stdscr, TRUE);
    colors_init();

    clear();
    refresh();

    measure_layout(state);
    layout_fits = create_panels(state);
    return 0;
}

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

    for (int id = 0; id < PANEL_COUNT; id++) {
        wnoutrefresh(panels[id]);
    }
    doupdate();
}

void screen_wait_for_key(void) {
    if (!curses_active || !interactive) {
        return;
    }

    flushinp();
    getch();
}

void screen_close(void) {
    if (!curses_active) {
        return;
    }

    for (int id = 0; id < PANEL_COUNT; id++) {
        if (panels[id] != NULL) {
            delwin(panels[id]);
            panels[id] = NULL;
        }
    }
    endwin();
    curses_active = false;
}
