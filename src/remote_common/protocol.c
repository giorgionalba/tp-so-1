#include "protocol.h"

#include "args.h"
#include "net.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define U8_WIRE_SIZE 1
#define U16_WIRE_SIZE 2
#define U32_WIRE_SIZE 4

/* x, y, score y blocked de un jugador. */
#define PLAYER_WIRE_SIZE (U16_WIRE_SIZE + U16_WIRE_SIZE + U32_WIRE_SIZE + U8_WIRE_SIZE)
/* Cantidad de jugadores, mas los jugadores en si. */
#define STATE_HEADER_MAX_SIZE (U8_WIRE_SIZE + MAX_PLAYERS * PLAYER_WIRE_SIZE)
#define HANDSHAKE_WIRE_SIZE (U16_WIRE_SIZE + U16_WIRE_SIZE + U8_WIRE_SIZE)
#define MOVE_WIRE_SIZE U8_WIRE_SIZE

static void put_u8(unsigned char **cursor, unsigned char value) {
    **cursor = value;
    *cursor += U8_WIRE_SIZE;
}

static void put_u16(unsigned char **cursor, unsigned short value) {
    uint16_t encoded = htons(value);
    memcpy(*cursor, &encoded, sizeof(encoded));
    *cursor += U16_WIRE_SIZE;
}

static void put_u32(unsigned char **cursor, unsigned int value) {
    uint32_t encoded = htonl(value);
    memcpy(*cursor, &encoded, sizeof(encoded));
    *cursor += U32_WIRE_SIZE;
}

static unsigned char take_u8(const unsigned char **cursor) {
    unsigned char value = **cursor;
    *cursor += U8_WIRE_SIZE;
    return value;
}

static unsigned short take_u16(const unsigned char **cursor) {
    uint16_t encoded;
    memcpy(&encoded, *cursor, sizeof(encoded));
    *cursor += U16_WIRE_SIZE;
    return ntohs(encoded);
}

static unsigned int take_u32(const unsigned char **cursor) {
    uint32_t encoded;
    memcpy(&encoded, *cursor, sizeof(encoded));
    *cursor += U32_WIRE_SIZE;
    return ntohl(encoded);
}

static size_t board_size(const GameState *state) {
    return (size_t)state->width * (size_t)state->height;
}

/* Valor de una variable de entorno numerica; si no esta o no parsea, el
 * fallback. Se ignora en silencio un valor invalido a proposito: la partida
 * tiene que arrancar igual con el default, no fallar por una variable mal
 * escrita. */
static unsigned short env_ushort_or(const char *name, unsigned short fallback) {
    const char *configured = getenv(name);
    unsigned short parsed;
    if (configured != NULL && parse_ushort(configured, &parsed) == 0) {
        return parsed;
    }
    return fallback;
}

unsigned short protocol_port_for_id(unsigned char id) {
    unsigned short base = env_ushort_or(REMOTE_PORT_BASE_ENV, REMOTE_PORT_BASE_DEFAULT);
    return (unsigned short)(base + id);
}

unsigned int protocol_accept_timeout_sec(void) {
    return env_ushort_or(REMOTE_ACCEPT_TIMEOUT_ENV, REMOTE_ACCEPT_TIMEOUT_DEFAULT_SEC);
}

unsigned int protocol_connect_timeout_sec(void) {
    return env_ushort_or(REMOTE_CONNECT_TIMEOUT_ENV, REMOTE_CONNECT_TIMEOUT_DEFAULT_SEC);
}

int protocol_send_handshake(int fd, const RemoteHandshake *handshake) {
    unsigned char buffer[HANDSHAKE_WIRE_SIZE];
    unsigned char *cursor = buffer;

    put_u16(&cursor, handshake->width);
    put_u16(&cursor, handshake->height);
    put_u8(&cursor, handshake->id);

    return send_all(fd, buffer, sizeof(buffer));
}

int protocol_recv_handshake(int fd, RemoteHandshake *handshake) {
    unsigned char buffer[HANDSHAKE_WIRE_SIZE];
    if (recv_all(fd, buffer, sizeof(buffer)) == -1) {
        return -1;
    }

    const unsigned char *cursor = buffer;
    handshake->width = take_u16(&cursor);
    handshake->height = take_u16(&cursor);
    handshake->id = take_u8(&cursor);

    return 0;
}

int protocol_send_state(int fd, const GameState *state) {
    unsigned char buffer[STATE_HEADER_MAX_SIZE];
    unsigned char *cursor = buffer;

    put_u8(&cursor, state->player_count);
    for (unsigned char id = 0; id < state->player_count; id++) {
        const Player *player = &state->players[id];
        put_u16(&cursor, player->x);
        put_u16(&cursor, player->y);
        put_u32(&cursor, player->score);
        put_u8(&cursor, player->blocked ? 1 : 0);
    }

    if (send_all(fd, buffer, (size_t)(cursor - buffer)) == -1) {
        return -1;
    }

    /* El tablero va tal cual: es un arreglo de bytes, sin endianness. */
    return send_all(fd, state->board, board_size(state));
}

int protocol_recv_state(int fd, GameState *state) {
    unsigned char count;
    if (recv_all(fd, &count, U8_WIRE_SIZE) == -1) {
        return -1;
    }
    if (count > MAX_PLAYERS) {
        errno = EPROTO;
        return -1;
    }

    unsigned char buffer[MAX_PLAYERS * PLAYER_WIRE_SIZE];
    size_t players_size = (size_t)count * PLAYER_WIRE_SIZE;
    if (recv_all(fd, buffer, players_size) == -1) {
        return -1;
    }

    state->player_count = count;
    const unsigned char *cursor = buffer;
    for (unsigned char id = 0; id < count; id++) {
        Player *player = &state->players[id];
        player->x = take_u16(&cursor);
        player->y = take_u16(&cursor);
        player->score = take_u32(&cursor);
        player->blocked = take_u8(&cursor) != 0;
    }

    return recv_all(fd, state->board, board_size(state));
}

int protocol_send_move(int fd, unsigned char move) {
    return send_all(fd, &move, MOVE_WIRE_SIZE);
}

int protocol_recv_move(int fd, unsigned char *move) {
    return recv_all(fd, move, MOVE_WIRE_SIZE);
}
