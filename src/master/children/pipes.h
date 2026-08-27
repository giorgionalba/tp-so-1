#ifndef PIPES_H
#define PIPES_H

#include "chompchamps.h"

/*
 * Extremos del pipe anonimo de un jugador. read_fd lo conserva el master
 * para leer sus solicitudes de movimiento (via pselect); write_fd se le
 * entrega al proceso jugador (dup2 a stdout) al crearlo y luego el
 * master lo cierra: si el master se quedara con una copia abierta del
 * extremo de escritura, nunca vería EOF en read_fd aunque el jugador
 * terminara, y no podria detectar que quedo bloqueado.
 */
typedef struct {
    int read_fd;
    int write_fd;
} PlayerPipe;

/*
 * Crea un pipe anonimo por cada uno de los primeros player_count
 * jugadores, dejando los descriptores en pipes[0..player_count-1].
 *
 * Si falla la creacion de alguno, cierra los pipes ya creados antes de
 * devolver el error (mismo criterio de rollback que shm_map/sync_init).
 *
 * Devuelve 0 en exito, -1 y errno en error.
 */
int pipes_create(PlayerPipe pipes[], unsigned char player_count);

/*
 * Cierra ambos extremos de los primeros player_count pipes. Ignora los
 * descriptores que ya esten cerrados. Pensado para el cleanup final del
 * master, una vez terminado el juego.
 */
void pipes_close_all(PlayerPipe pipes[], unsigned char player_count);

/*
 * Cierra el extremo de lectura del pipe del jugador player_id y lo deja
 * en -1. Se llama apenas el master detecta EOF (o un error de lectura)
 * en ese pipe: libera el descriptor de inmediato en vez de esperar al
 * cleanup final, y deja pipes[player_id].read_fd == -1 como la marca de
 * que el proceso de ese jugador ya termino -- distinta de
 * state->players[player_id].blocked (ver board_update_blocked_players en
 * board.h), que indica que no le quedan movidas validas y puede ser true
 * con el proceso todavia vivo. finish.c usa esta distincion para saber a
 * quien todavia hay que liberarle player_turn antes de esperarlo.
 */
void pipes_close_read(PlayerPipe pipes[], unsigned char player_id);

#endif
