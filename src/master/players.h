#ifndef PLAYERS_H
#define PLAYERS_H

#include "chompchamps.h"

/*
 * Inicializa el nombre de los primeros player_count jugadores de
 * state->players, tomando el nombre de archivo (sin directorios) de la
 * ruta de su binario en player_paths[id]. Lo trunca a PLAYER_NAME_LEN - 1
 * caracteres si hace falta, dejando siempre el string null-terminated.
 *
 * player_paths debe tener al menos player_count elementos validos; lo
 * garantiza MasterConfig una vez pasado por parse_master_args().
 */
void players_init_names(GameState *state, const char *player_paths[], unsigned char player_count);

#endif
