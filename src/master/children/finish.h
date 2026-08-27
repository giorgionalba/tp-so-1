#ifndef FINISH_H
#define FINISH_H

#include "chompchamps.h"
#include "pipes.h"

#include <sys/types.h>

/*
 * Finalizacion ordenada del juego: espera a que terminen la vista y todos
 * los jugadores, e imprime por cada uno como termino -- su valor de
 * retorno si hizo exit, o la señal que lo termino si aplica --, sumando
 * el puntaje en el caso de los jugadores. El enunciado pide expresamente
 * esperarlos, no matarlos: cada hijo termina por su cuenta al ver
 * game_over.
 *
 * Debe llamarse una vez que el loop principal termino y game_over ya
 * quedo publicado en el estado (ver game_loop_run), y antes de liberar
 * pipes, semaforos y memoria compartida (ver pipes_close_all,
 * sync_destroy, shm_*): los hijos siguen usando todo eso hasta terminar.
 *
 * Antes de esperar libera player_turn de cada jugador cuyo proceso
 * todavia no confirmo haber terminado -- es decir, pipes[id].read_fd !=
 * -1 (ver pipes.h). Ojo, esto NO es lo mismo que state->players[id].
 * blocked: ese flag tambien se pone en true cuando a un jugador se le
 * acaban las movidas posibles (ver board_update_blocked_players en
 * board.h) con su proceso todavia vivo, dormido en su propio
 * sem_wait(player_turn[id]) esperando a que el master lo libere una
 * ultima vez para que note game_over y termine. Si esta funcion se
 * guiara por blocked en vez de por el fd, ese jugador nunca recibiria el
 * post y waitpid se colgaria esperandolo para siempre.
 *
 * view_pid debe ser el que devolvio view_spawn, o NO_VIEW_PID si no hay
 * vista configurada (ver view.h).
 *
 * Devuelve 0 en exito, -1 y errno si player_turn_release o waitpid
 * fallan.
 */
int finish_wait_children(const GameState *state, GameSync *sync, const PlayerPipe pipes[], pid_t view_pid,
                          unsigned char player_count);

#endif
