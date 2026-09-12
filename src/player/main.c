// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "args.h"
#include "chompchamps.h"
#include "player_loop.h"
#include "shm.h"

#include <stdio.h>

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Uso: %s <ancho> <alto> <id>\n", argv[0]);
        return 1;
    }

    unsigned short width, height, id;
    if (parse_ushort(argv[1], &width) == -1 || parse_ushort(argv[2], &height) == -1 ||
        parse_ushort(argv[3], &id) == -1) {
        fprintf(stderr, "Error: ancho, alto e id deben ser enteros no negativos\n");
        return 1;
    }

    if (id >= MAX_PLAYERS) {
        fprintf(stderr, "Error: id debe estar entre 0 y %d\n", MAX_PLAYERS - 1);
        return 1;
    }

    GameState *state;
    if (shm_attach_state(width, height, &state) == -1) {
        perror("shm_attach_state");
        return 1;
    }

    GameSync *sync;
    if (shm_attach_sync(&sync) == -1) {
        perror("shm_attach_sync");
        shm_unmap_state(state, width, height);
        return 1;
    }

    int result = player_loop_run(state, sync, (unsigned char)id);
    if (result == -1) {
        perror("player_loop_run");
    }

    shm_unmap_sync(sync);
    shm_unmap_state(state, width, height);
    return result == -1 ? 1 : 0;
}
