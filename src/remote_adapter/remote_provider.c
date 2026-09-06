#include "remote_provider.h"

#include "protocol.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

/* Cualquier fallo devuelve false, que para adapter_run es "no tengo
 * movimiento": el adapter termina de forma ordenada y el master lo ve como
 * cualquier jugador que se va (EOF en el pipe, jugador bloqueado). Asi una
 * caida del remote_player no cuelga ni rompe la partida del resto. */
static bool remote_decide_move(void *ctx, const GameState *state, unsigned char id, unsigned char *move) {
    RemoteProvider *remote = ctx;
    /* El remote_player ya sabe que jugador es: se lo dijo el handshake. */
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
    MoveProvider provider = {.ctx = context, .decide_move = remote_decide_move};
    return provider;
}
