#include "args.h"
#include "chompchamps.h"
#include "net.h"
#include "protocol.h"
#include "strategy.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Decide movimientos para un remote_adapter que corre junto al master, tal vez
 * en otra maquina. Este proceso no ve la memoria compartida ni los semaforos
 * del juego: todo lo que sabe del tablero le llega por el socket. */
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

    fprintf(stderr, "remote_player: conectando a %s:%hu\n", argv[1], port);
    int fd = net_connect_retry(argv[1], port, REMOTE_CONNECT_TIMEOUT_SEC);
    if (fd == -1) {
        fprintf(stderr, "remote_player: no se pudo conectar a %s:%hu (%s)\n", argv[1], port,
                strerror(errno));
        return 1;
    }

    RemoteHandshake handshake;
    if (protocol_recv_handshake(fd, &handshake) == -1) {
        fprintf(stderr, "remote_player: no se pudo recibir el handshake (%s)\n", strerror(errno));
        net_close(fd);
        return 1;
    }

    /* Copia local del estado, reconstruida en cada turno con lo que manda el
     * adapter. Tiene la misma forma que la GameState del juego para poder
     * reutilizar strategy_decide_move tal cual. */
    GameState *state = malloc(game_state_size(handshake.width, handshake.height));
    if (state == NULL) {
        fprintf(stderr, "remote_player: no hay memoria para el tablero\n");
        net_close(fd);
        return 1;
    }
    state->width = handshake.width;
    state->height = handshake.height;

    fprintf(stderr, "remote_player: conectado como jugador %u en un tablero de %hux%hu\n",
            (unsigned int)handshake.id, handshake.width, handshake.height);

    int result = 0;
    for (;;) {
        if (protocol_recv_state(fd, state) == -1) {
            /* Al terminar la partida el adapter cierra la conexion, asi que
             * esta es la salida normal y no un error. */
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
    net_close(fd);
    return result == -1 ? 1 : 0;
}
