#ifndef REMOTE_PROVIDER_H
#define REMOTE_PROVIDER_H

#include "adapter_loop.h"

/* Contexto del provider TCP: la conexion ya establecida con el remote_player.
 * Es lo que viaja en el campo ctx del MoveProvider, para que decide_move sepa
 * por que socket preguntar. */
typedef struct {
    int fd;
} RemoteProvider;

/* Arma el MoveProvider que le pide cada movimiento al remote_player conectado.
 * El socket lo abre y lo cierra quien construye el contexto (main.c), no el
 * provider ni el bucle. */
MoveProvider remote_provider_make(RemoteProvider *context);

#endif
