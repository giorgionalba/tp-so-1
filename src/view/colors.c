// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "colors.h"

#define EXTENDED_PALETTE_COLORS 256

typedef struct {
    short trail;
    short head;
} PlayerColors;

static const PlayerColors PALETTE_EXTENDED[MAX_PLAYERS] = {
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

static const PlayerColors PALETTE_BASIC[MAX_PLAYERS] = {
    {COLOR_RED, COLOR_RED},         {COLOR_GREEN, COLOR_GREEN},
    {COLOR_YELLOW, COLOR_YELLOW},   {COLOR_BLUE, COLOR_BLUE},
    {COLOR_MAGENTA, COLOR_MAGENTA}, {COLOR_CYAN, COLOR_CYAN},
    {COLOR_RED, COLOR_RED},         {COLOR_GREEN, COLOR_GREEN},
    {COLOR_YELLOW, COLOR_YELLOW},
};

typedef struct {
    short extended;
    short basic;
    attr_t attrs;
} UiStyle;

static const UiStyle UI_STYLES[UI_ELEMENT_COUNT] = {
    [UI_BORDER] = {240, COLOR_WHITE, A_DIM},      /* gris oscuro */
    [UI_TITLE] = {51, COLOR_CYAN, A_BOLD},        /* cyan brillante */
    [UI_HEADING] = {250, COLOR_WHITE, A_BOLD},    /* gris claro */
    [UI_REWARD] = {244, COLOR_WHITE, A_DIM},      /* gris medio */
    [UI_ALERT] = {196, COLOR_RED, A_BOLD},        /* rojo */
    [UI_HINT] = {244, COLOR_WHITE, A_DIM},        /* gris medio */
    [UI_WINNER] = {226, COLOR_YELLOW, A_BOLD},    /* amarillo */
};

#define PAIR_TRAIL_BASE 1
#define PAIR_HEAD_BASE (PAIR_TRAIL_BASE + MAX_PLAYERS)
#define PAIR_LABEL_BASE (PAIR_HEAD_BASE + MAX_PLAYERS)
#define PAIR_UI_BASE (PAIR_LABEL_BASE + MAX_PLAYERS)

static bool colors_available = false;

static void register_player_pairs(const PlayerColors *palette, short background) {
    for (short id = 0; id < MAX_PLAYERS; id++) {
        init_pair(PAIR_TRAIL_BASE + id, COLOR_BLACK, palette[id].trail);
        init_pair(PAIR_HEAD_BASE + id, COLOR_BLACK, palette[id].head);
        init_pair(PAIR_LABEL_BASE + id, palette[id].head, background);
    }
}

static void register_ui_pairs(bool extended, short background) {
    for (short element = 0; element < UI_ELEMENT_COUNT; element++) {
        short color = extended ? UI_STYLES[element].extended : UI_STYLES[element].basic;
        init_pair(PAIR_UI_BASE + element, color, background);
    }
}

void colors_init(void) {
    colors_available = has_colors();
    if (!colors_available) {
        return;
    }

    start_color();
    short background = use_default_colors() == OK ? -1 : COLOR_BLACK;

    bool extended = COLORS >= EXTENDED_PALETTE_COLORS;

    register_player_pairs(extended ? PALETTE_EXTENDED : PALETTE_BASIC, background);
    register_ui_pairs(extended, background);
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
