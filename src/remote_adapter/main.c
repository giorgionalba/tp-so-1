#include "adapter_loop.h"
#include "args.h"
#include "chompchamps.h"
#include "shm.h"
#include "strategy.h"

#include <stdbool.h>
#include <stdio.h>

/* v1 sin TCP: el provider decide localmente, igual que el player normal.
 * Sirve para validar el bucle de adapter_loop.c contra el master (propio y
 * de referencia) antes de reemplazar esta funcion por una que le pregunte
 * el movimiento al remote_player via socket. */
static bool local_decide_move(void *ctx, const GameState *state, unsigned char id, unsigned char *move) {
    (void)ctx;
    return strategy_decide_move(state, id, move);
}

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

    MoveProvider provider = {.ctx = NULL, .decide_move = local_decide_move};
    int result = adapter_run(state, sync, (unsigned char)id, width, height, &provider);
    if (result == -1) {
        perror("adapter_run");
    }

    shm_unmap_sync(sync);
    shm_unmap_state(state, width, height);
    return result == -1 ? 1 : 0;
}
