#include "colors.h"

/* La paleta usa indices de la tabla de 256 colores. */
#define REQUIRED_COLORS 256

typedef struct {
    short trail;
    short head;
} PlayerColors;

/* Un tono fijo por jugador, repartidos por la rueda de color para que dos
 * jugadores no se confundan entre si. Cada uno lleva dos variantes: la estela
 * oscura (celdas ya capturadas) y la cabeza clara (posicion actual), de modo
 * que la cabeza resalte sobre su propio rastro y el id en negro se lea. */
static const PlayerColors PLAYER_PALETTE[MAX_PLAYERS] = {
    {160, 217}, /* rojo */
    {208, 223}, /* naranja */
    {142, 229}, /* amarillo */
    {34, 157},  /* verde */
    {30, 123},  /* turquesa */
    {27, 153},  /* azul */
    {93, 183},  /* violeta */
    {127, 213}, /* magenta */
    {205, 218}, /* rosa */
};

typedef struct {
    short color;
    attr_t attrs;
} UiStyle;

static const UiStyle UI_STYLES[UI_ELEMENT_COUNT] = {
    [UI_BORDER] = {240, A_DIM},    /* gris oscuro */
    [UI_TITLE] = {51, A_BOLD},     /* cyan brillante */
    [UI_HEADING] = {250, A_BOLD},  /* gris claro */
    [UI_REWARD] = {244, A_DIM},    /* gris medio */
    [UI_ALERT] = {196, A_BOLD},    /* rojo */
    [UI_HINT] = {244, A_DIM},      /* gris medio */
    [UI_WINNER] = {226, A_BOLD},   /* amarillo */
};

#define PAIR_TRAIL_BASE 1
#define PAIR_HEAD_BASE (PAIR_TRAIL_BASE + MAX_PLAYERS)
#define PAIR_LABEL_BASE (PAIR_HEAD_BASE + MAX_PLAYERS)
#define PAIR_UI_BASE (PAIR_LABEL_BASE + MAX_PLAYERS)

static bool colors_available = false;

static void register_player_pairs(short background) {
    for (short id = 0; id < MAX_PLAYERS; id++) {
        init_pair(PAIR_TRAIL_BASE + id, COLOR_BLACK, PLAYER_PALETTE[id].trail);
        init_pair(PAIR_HEAD_BASE + id, COLOR_BLACK, PLAYER_PALETTE[id].head);
        init_pair(PAIR_LABEL_BASE + id, PLAYER_PALETTE[id].head, background);
    }
}

static void register_ui_pairs(short background) {
    for (short element = 0; element < UI_ELEMENT_COUNT; element++) {
        init_pair(PAIR_UI_BASE + element, UI_STYLES[element].color, background);
    }
}

void colors_init(void) {
    if (!has_colors()) {
        return;
    }

    start_color();

    /* COLORS solo queda definido despues de start_color(). Si el terminal no
     * llega, los init_pair con indices de la tabla de 256 fallarian y las
     * celdas saldrian todas iguales: se dibuja en monocromo. */
    if (COLORS < REQUIRED_COLORS) {
        return;
    }

    colors_available = true;
    short background = use_default_colors() == OK ? -1 : COLOR_BLACK;

    register_player_pairs(background);
    register_ui_pairs(background);
}

attr_t ui_attr(UiElement element) {
    attr_t attrs = UI_STYLES[element].attrs;
    return colors_available ? attrs | (attr_t)COLOR_PAIR(PAIR_UI_BASE + element) : attrs;
}

attr_t player_trail_attr(unsigned char id) {
    return colors_available ? (attr_t)COLOR_PAIR(PAIR_TRAIL_BASE + id) : A_REVERSE;
}

attr_t player_head_attr(unsigned char id) {
    return colors_available ? (attr_t)COLOR_PAIR(PAIR_HEAD_BASE + id) : A_REVERSE;
}

attr_t player_label_attr(unsigned char id) {
    return colors_available ? (attr_t)COLOR_PAIR(PAIR_LABEL_BASE + id) : A_NORMAL;
}
