#ifndef ADAPTER_LOOP_H
#define ADAPTER_LOOP_H

#include "chompchamps.h"

#include <stdbool.h>

/* Interfaz para decidir el movimiento del remote_adapter (patron Adapter):
 * la implementacion final le pregunta al remote_player por TCP; la v1 usa
 * un stub local (ver main.c) para validar el bucle contra el master antes
 * de meter sockets. decide_move recibe una copia de GameState tomada bajo
 * state_read_lock ya liberado, asi que puede tardar lo que haga falta (un
 * round-trip de red, en la version final) sin bloquear al master. */
typedef struct {
    void *ctx;
    bool (*decide_move)(void *ctx, const GameState *state, unsigned char id, unsigned char *move);
} MoveProvider;

int adapter_run(GameState *state, GameSync *sync, unsigned char id, unsigned short width,
                 unsigned short height, const MoveProvider *provider);

#endif
