#ifndef SCREEN_H
#define SCREEN_H

#include "chompchamps.h"

int screen_open(const GameState *state);
void screen_draw(const GameState *state);
void screen_wait_for_key(void);
void screen_close(void);

#endif
