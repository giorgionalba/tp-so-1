#ifndef COLORS_H
#define COLORS_H

#include "chompchamps.h"

#include <ncurses.h>

typedef enum {
    UI_BORDER,
    UI_TITLE,
    UI_HEADING,
    UI_REWARD,
    UI_ALERT,
    UI_HINT,
    UI_WINNER,
    UI_ELEMENT_COUNT
} UiElement;

void colors_init(void);
attr_t ui_attr(UiElement element);
attr_t player_trail_attr(unsigned char id);
attr_t player_head_attr(unsigned char id);
attr_t player_label_attr(unsigned char id);

#endif
