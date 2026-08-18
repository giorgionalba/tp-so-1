#ifndef PLAYERS_H
#define PLAYERS_H

#include "chompchamps.h"
#include "pipes.h"

/*
 * Inicializa el nombre de los primeros player_count jugadores de
 * state->players, tomando el nombre de archivo (sin directorios) de la
 * ruta de su binario en player_paths[id]. Lo trunca a PLAYER_NAME_LEN - 1
 * caracteres si hace falta, dejando siempre el string null-terminated.
 *
 * player_paths debe tener al menos player_count elementos validos; lo
 * garantiza MasterConfig una vez pasado por parse_master_args().
 */
void players_init_names(GameState *state, const char *player_paths[], unsigned char player_count);

/*
 * Crea un proceso por cada uno de los primeros player_count jugadores de
 * state->players, mediante fork + exec de player_paths[id] con argv
 * <ancho> <alto> <id> (requiere state->width/height ya seteados). En el
 * hijo, redirige el extremo de escritura de pipes[id] a stdout (dup2) y
 * cierra el resto de los descriptores de pipes antes de exec: si el hijo
 * se quedara con una copia abierta del extremo de escritura de otro
 * jugador, el master nunca veria EOF en el pipe de ese jugador aunque
 * terminara, y no podria detectar que quedo bloqueado.
 *
 * En el padre, guarda el pid resultante en state->players[id].pid y
 * cierra pipes[id].write_fd (el master no debe conservar el extremo de
 * escritura, ver pipes.h).
 *
 * Si el fork de algun jugador falla, mata (SIGKILL) y espera (waitpid) a
 * los ya creados antes de devolver el error: en este punto del arranque
 * los jugadores no tienen nada que limpiar todavia, asi que no tiene
 * sentido darles la chance de reaccionar a una senal manejable como
 * SIGTERM. Los pipes quedan intactos; el caller se encarga de cerrarlos
 * (ver pipes_close_all).
 *
 * Devuelve 0 en exito, -1 y errno en error.
 */
int players_spawn(GameState *state, const char *player_paths[], PlayerPipe pipes[], unsigned char player_count);

/*
 * Mata (SIGKILL) y espera (waitpid) a los primeros `count` jugadores de
 * state->players. Pensada tanto para el rollback interno de un
 * players_spawn parcial como para que el caller la reuse si necesita
 * abortar a los jugadores ya creados por una falla posterior (por
 * ejemplo, si el fork del proceso de la vista falla, ver view_spawn).
 */
void players_kill_all(GameState *state, unsigned char count);

#endif
