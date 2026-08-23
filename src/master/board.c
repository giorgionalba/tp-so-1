#include "board.h"

#include <stdlib.h>

/*
 * Busca, entre 1 y player_count columnas de sectores, la cantidad de
 * columnas que hace que cada sector (width/cols x height/rows) se
 * acerque mas a ser cuadrado. Ante un empate se queda con la primera
 * encontrada (menor cantidad de columnas), asi el resultado es
 * determinístico.
 *
 * player_count debe ser >= 1 (el caller lo garantiza).
 */
static unsigned char best_sector_columns(unsigned short width, unsigned short height,
                                          unsigned char player_count) {
    unsigned char best_cols = 1;
    int best_diff = -1;

    for (unsigned char cols = 1; cols <= player_count; cols++) {
        unsigned char rows = (unsigned char)((player_count + cols - 1) / cols);
        int sector_w = width / cols;
        int sector_h = height / rows;
        int diff = sector_w > sector_h ? sector_w - sector_h : sector_h - sector_w;
        if (best_diff == -1 || diff < best_diff) {
            best_diff = diff;
            best_cols = cols;
        }
    }
    return best_cols;
}

void board_generate_rewards(GameState *state, unsigned int seed) {
    unsigned int rng_state = seed;
    size_t cell_count = (size_t)state->width * (size_t)state->height;
    int reward_span = CELL_REWARD_MAX - CELL_REWARD_MIN + 1;

    for (size_t i = 0; i < cell_count; i++) {
        state->board[i] = (signed char)(CELL_REWARD_MIN + rand_r(&rng_state) % reward_span);
    }
}

void board_place_players(GameState *state, unsigned char player_count) {
    if (player_count == 0) {
        return;
    }

    unsigned short width = state->width;
    unsigned short height = state->height;

    unsigned char cols = best_sector_columns(width, height, player_count);
    unsigned char rows = (unsigned char)((player_count + cols - 1) / cols);
    unsigned short sector_w = (unsigned short)(width / cols);
    unsigned short sector_h = (unsigned short)(height / rows);

    for (unsigned char id = 0; id < player_count; id++) {
        unsigned char col = (unsigned char)(id % cols);
        unsigned char row = (unsigned char)(id / cols);

        unsigned short x = (unsigned short)(col * sector_w + sector_w / 2);
        unsigned short y = (unsigned short)(row * sector_h + sector_h / 2);

        state->players[id].x = x;
        state->players[id].y = y;
        state->board[(size_t)y * width + x] = (signed char)(-(int)id);
    }
}

/*
 * Indica si (x, y) es un destino valido para moverse: cae dentro del
 * tablero y su celda no esta capturada todavia. Coordenadas fuera de
 * rango se reciben como int (no unsigned short) a proposito, ya que
 * player->x + MOVE_DX[dir] puede dar negativo.
 */
static bool cell_is_capturable(const GameState *state, int x, int y) {
    if (x < 0 || x >= state->width || y < 0 || y >= state->height) {
        return false;
    }
    return state->board[(size_t)y * state->width + x] >= CELL_REWARD_MIN;
}

bool board_apply_move(GameState *state, unsigned char id, unsigned char dir) {
    Player *player = &state->players[id];
    bool valid = false;

    if (dir < NUM_DIRECTIONS) {
        int x = (int)player->x + MOVE_DX[dir];
        int y = (int)player->y + MOVE_DY[dir];

        if (cell_is_capturable(state, x, y)) {
            size_t idx = (size_t)y * state->width + x;
            player->score += (unsigned int)state->board[idx];
            state->board[idx] = (signed char)(-(int)id);
            player->x = (unsigned short)x;
            player->y = (unsigned short)y;
            valid = true;
        }
    }

    if (valid) {
        player->valid_moves++;
    } else {
        player->invalid_moves++;
    }
    return valid;
}

/*
 * Indica si el jugador `id` tiene al menos una celda adyacente
 * capturable (ver cell_is_capturable), es decir, si le queda alguna
 * movida valida.
 */
static bool player_has_valid_move(const GameState *state, unsigned char id) {
    const Player *player = &state->players[id];

    for (unsigned char dir = 0; dir < NUM_DIRECTIONS; dir++) {
        int x = (int)player->x + MOVE_DX[dir];
        int y = (int)player->y + MOVE_DY[dir];
        if (cell_is_capturable(state, x, y)) {
            return true;
        }
    }
    return false;
}

void board_update_blocked_players(GameState *state, unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        if (!state->players[id].blocked && !player_has_valid_move(state, id)) {
            state->players[id].blocked = true;
        }
    }
}
