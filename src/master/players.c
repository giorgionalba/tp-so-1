#include "players.h"

#include <string.h>

/*
 * Devuelve un puntero al nombre de archivo al final de `path`, sin el
 * directorio (ej. "bin/jugador_greedy" -> "jugador_greedy"). No usa
 * basename(3) porque su version POSIX (<libgen.h>) puede modificar el
 * string de entrada, y path viene de config.player_paths (apunta a argv,
 * no se debe mutar).
 */
static const char *path_basename(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

void players_init_names(GameState *state, const char *player_paths[], unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        const char *base = path_basename(player_paths[id]);

        size_t i = 0;
        for (; i < PLAYER_NAME_LEN - 1 && base[i] != '\0'; i++) {
            state->players[id].name[i] = base[i];
        }
        state->players[id].name[i] = '\0';
    }
}
