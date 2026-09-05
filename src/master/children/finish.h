#ifndef FINISH_H
#define FINISH_H

#include "chompchamps.h"
#include "pipes.h"

#include <sys/types.h>

/*
 * Terminacion normal: libera a los jugadores vivos y espera a todos los hijos,
 * reportando como salio cada uno.
 */
int finish_wait_children(const GameState *state, GameSync *sync, const PlayerPipe pipes[], pid_t view_pid,
                          unsigned char player_count);

/*
 * Camino de error, cuando el master no puede seguir operando y sus hijos
 * pueden haber quedado vivos y bloqueados. En vez de matarlos con SIGKILL les
 * avisa por el mismo protocolo del cierre normal y les cierra los pipes, para
 * que cada uno termine solo y libere sus recursos, y despues los cosecha.
 */
void finish_abort_children(GameState *state, GameSync *sync, PlayerPipe pipes[], pid_t view_pid,
                            unsigned char player_count);

#endif
