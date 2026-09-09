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

/* Cada cuanto se reintenta mientras el adapter todavia no esta listo. */
#define CONNECT_RETRY_INTERVAL_SEC 1

/* Conecta y completa el handshake, reintentando hasta timeout_sec.
 *
 * No alcanza con reintentar solo el connect: a traves de un tunel SSH el
 * connect local siempre tiene exito (lo acepta el ssh) aunque del otro lado
 * todavia no haya nadie escuchando, y el fallo recien aparece al no llegar el
 * handshake. Por eso se reintenta el par completo y se cierra el socket entre
 * intento e intento. */
static int connect_and_handshake(const char *host, unsigned short port, unsigned int timeout_sec,
                                  RemoteHandshake *handshake) {
    unsigned int waited = 0;

    for (;;) {
        int fd = net_connect(host, port);
        if (fd != -1) {
            if (protocol_recv_handshake(fd, handshake) == 0) {
                return fd;
            }
            net_close(fd);
        }

        if (waited >= timeout_sec) {
            /* Se conserva el errno del ultimo intento. */
            return -1;
        }
        sleep(CONNECT_RETRY_INTERVAL_SEC);
        waited += CONNECT_RETRY_INTERVAL_SEC;
    }
}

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
