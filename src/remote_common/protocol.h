#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "chompchamps.h"

/* Formato de cable entre remote_adapter (servidor) y remote_player (cliente).
 *
 *   1. handshake, una sola vez al conectar:  adapter -> player
 *      ancho, alto e id del jugador, que no cambian en toda la partida.
 *   2. por turno:                            adapter -> player
 *      snapshot del estado (jugadores + tablero).
 *   3. respuesta del turno:                  player  -> adapter
 *      un byte: 0..NUM_DIRECTIONS-1 es el movimiento elegido, y
 *      REMOTE_MOVE_NONE significa "no tengo movimiento valido".
 *
 * Los campos multibyte viajan en network byte order; el tablero son
 * signed char, asi que no depende del endianness. No se manda la struct
 * GameState en crudo justamente para no depender del padding ni del tamaño
 * de los tipos de cada arquitectura. */

/* Los movimientos validos son 0..7, asi que este valor nunca colisiona. */
#define REMOTE_MOVE_NONE 0xFF

/* El master le fija el argv al adapter (ancho, alto, id), asi que no puede
 * recibir un puerto por linea de comandos: lo deriva de su id. La base se
 * puede cambiar por variable de entorno, que el adapter hereda del master
 * via execv sin que el master sepa nada de esto. */
#define REMOTE_PORT_BASE_DEFAULT 9000
#define REMOTE_PORT_BASE_ENV "CHOMPCHAMPS_PORT_BASE"

/* Cuanto espera el adapter a que aparezca su remote_player, y cuanto reintenta
 * el remote_player conectarse. Son cotas, no esperas infinitas: el master
 * espera a que sus hijos terminen, asi que un adapter colgado lo cuelga a el.
 * Los 30 segundos por defecto alcanzan cuando todo corre en la misma maquina,
 * pero se quedan cortos en un armado de dos maquinas (arrancar el master por
 * ssh, cambiar de terminal, levantar los players), asi que ambos son
 * configurables por variable de entorno. */
#define REMOTE_ACCEPT_TIMEOUT_DEFAULT_SEC 30
#define REMOTE_ACCEPT_TIMEOUT_ENV "CHOMPCHAMPS_ACCEPT_TIMEOUT"
#define REMOTE_CONNECT_TIMEOUT_DEFAULT_SEC 30
#define REMOTE_CONNECT_TIMEOUT_ENV "CHOMPCHAMPS_CONNECT_TIMEOUT"

typedef struct {
    unsigned short width;
    unsigned short height;
    unsigned char id;
} RemoteHandshake;

/* Puerto en el que escucha el adapter del jugador id. */
unsigned short protocol_port_for_id(unsigned char id);

/* Cotas de espera, tomando la variable de entorno si esta seteada. */
unsigned int protocol_accept_timeout_sec(void);
unsigned int protocol_connect_timeout_sec(void);

int protocol_send_handshake(int fd, const RemoteHandshake *handshake);
int protocol_recv_handshake(int fd, RemoteHandshake *handshake);

/* Manda jugadores y tablero de state. */
int protocol_send_state(int fd, const GameState *state);

/* Completa state con lo recibido. El llamador tiene que haber seteado
 * width/height (del handshake) y reservado game_state_size(width, height). */
int protocol_recv_state(int fd, GameState *state);

int protocol_send_move(int fd, unsigned char move);
int protocol_recv_move(int fd, unsigned char *move);

#endif
