#include "remote_provider.h"

#include "protocol.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>


static bool tcp_decide_move(void *ctx, const GameState *state, unsigned char id, unsigned char *move) {
    RemoteProvider *remote = ctx;
    (void)id;

    if (protocol_send_state(remote->fd, state) == -1) {
        fprintf(stderr, "remote_adapter: no se pudo enviar el estado (%s)\n", strerror(errno));
        return false;
    }

    unsigned char response;
    if (protocol_recv_move(remote->fd, &response) == -1) {
        fprintf(stderr, "remote_adapter: no se pudo recibir el movimiento (%s)\n", strerror(errno));
        return false;
    }

    if (response == REMOTE_MOVE_NONE) {
        return false;
    }

    if (response >= NUM_DIRECTIONS) {
        fprintf(stderr, "remote_adapter: el remote_player respondio un movimiento invalido (%u)\n",
                (unsigned int)response);
        return false;
    }

    *move = response;
    return true;
}

MoveProvider remote_provider_make(RemoteProvider *context) {
    MoveProvider provider = {.ctx = context, .decide_move = tcp_decide_move};
    return provider;
}
