#ifndef PROTOCOL_H
#define PROTOCOL_H

#include "chompchamps.h"

#define REMOTE_MOVE_NONE 0xFF

#define REMOTE_PORT_BASE_DEFAULT 9000
#define REMOTE_PORT_BASE_ENV "CHOMPCHAMPS_PORT_BASE"

#define REMOTE_ACCEPT_TIMEOUT_DEFAULT_SEC 30
#define REMOTE_ACCEPT_TIMEOUT_ENV "CHOMPCHAMPS_ACCEPT_TIMEOUT"
#define REMOTE_CONNECT_TIMEOUT_DEFAULT_SEC 30
#define REMOTE_CONNECT_TIMEOUT_ENV "CHOMPCHAMPS_CONNECT_TIMEOUT"

typedef struct {
    unsigned short width;
    unsigned short height;
    unsigned char id;
} RemoteHandshake;

unsigned short protocol_port_for_id(unsigned char id);

unsigned int protocol_accept_timeout_sec(void);
unsigned int protocol_connect_timeout_sec(void);

int protocol_send_handshake(int fd, const RemoteHandshake *handshake);
int protocol_recv_handshake(int fd, RemoteHandshake *handshake);

int protocol_send_state(int fd, const GameState *state);
int protocol_recv_state(int fd, GameState *state);

int protocol_send_move(int fd, unsigned char move);
int protocol_recv_move(int fd, unsigned char *move);

#endif
