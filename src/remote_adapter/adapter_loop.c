#include "adapter_loop.h"

#include "sync.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int adapter_run(GameState *state, GameSync *sync, unsigned char id, unsigned short width,
                 unsigned short height, const MoveProvider *provider) {
    size_t snapshot_size = game_state_size(width, height);
    GameState *snapshot = malloc(snapshot_size);
    if (snapshot == NULL) {
        errno = ENOMEM;
        return -1;
    }

    int result = 0;
    for (;;) {
        if (sem_wait(&sync->player_turn[id]) == -1) {
            result = -1;
            break;
        }

        if (state_read_lock(sync) == -1) {
            result = -1;
            break;
        }
        /* Se copia el estado en vez de decidir con el lock tomado: decide_move
         * puede implicar un round-trip TCP con el remote_player, y retener
         * writer_mutex/state_mutex mientras dura la red congelaria al master
         * (y a todos los demas jugadores) por tiempo indeterminado. */
        memcpy(snapshot, state, snapshot_size);
        if (state_read_unlock(sync) == -1) {
            result = -1;
            break;
        }

        if (snapshot->game_over) {
            break;
        }

        unsigned char move;
        if (!provider->decide_move(provider->ctx, snapshot, id, &move)) {
            break;
        }

        if (write(STDOUT_FILENO, &move, 1) != 1) {
            result = -1;
            break;
        }
    }

    free(snapshot);
    return result;
}
