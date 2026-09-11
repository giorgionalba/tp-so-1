#include "args.h"
#include "chompchamps.h"
#include "net.h"
#include "protocol.h"
#include "strategy.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CONNECT_RETRY_INTERVAL_SEC 1

static int connect_and_handshake(const char *host, unsigned short port, unsigned int timeout_sec,
                                  RemoteHandshake *handshake) {
    unsigned int waited = 0;

    for (;;) {
        int fd = net_connect(host, port);
        if (fd != -1) {
            if (protocol_recv_handshake(fd, handshake) == 0) {
                return fd;
            }
            close(fd);
        }

        if (waited >= timeout_sec) {
            return -1;
        }
        sleep(CONNECT_RETRY_INTERVAL_SEC);
        waited += CONNECT_RETRY_INTERVAL_SEC;
    }
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <host> <puerto>\n", argv[0]);
        return 1;
    }

    unsigned short port;
    if (parse_ushort(argv[2], &port) == -1) {
        fprintf(stderr, "Error: puerto invalido: '%s'\n", argv[2]);
        return 1;
    }

    unsigned int connect_timeout = protocol_connect_timeout_sec();
    fprintf(stderr, "remote_player: conectando a %s:%hu (hasta %u segundos)\n", argv[1], port,
            connect_timeout);

    RemoteHandshake handshake;
    int fd = connect_and_handshake(argv[1], port, connect_timeout, &handshake);
    if (fd == -1) {
        fprintf(stderr, "remote_player: no se pudo establecer la conexion con %s:%hu (%s)\n",
                argv[1], port, strerror(errno));
        return 1;
    }

    GameState *state = malloc(game_state_size(handshake.width, handshake.height));
    if (state == NULL) {
        fprintf(stderr, "remote_player: no hay memoria para el tablero\n");
        close(fd);
        return 1;
    }
    state->width = handshake.width;
    state->height = handshake.height;

    fprintf(stderr, "remote_player: conectado como jugador %u en un tablero de %hux%hu\n",
            (unsigned int)handshake.id, handshake.width, handshake.height);

    int result = 0;
    for (;;) {
        if (protocol_recv_state(fd, state) == -1) {
            fprintf(stderr, "remote_player: se cerro la conexion, fin de la partida (%s)\n",
                    strerror(errno));
            break;
        }

        unsigned char move;
        unsigned char response =
            strategy_decide_move(state, handshake.id, &move) ? move : REMOTE_MOVE_NONE;

        if (protocol_send_move(fd, response) == -1) {
            fprintf(stderr, "remote_player: no se pudo enviar el movimiento (%s)\n", strerror(errno));
            result = -1;
            break;
        }

        if (response == REMOTE_MOVE_NONE) {
            fprintf(stderr, "remote_player: sin movimientos validos, termina\n");
            break;
        }
    }

    free(state);
    close(fd);
    return result == -1 ? 1 : 0;
}
