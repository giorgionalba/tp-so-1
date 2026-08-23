#ifndef FINISH_H
#define FINISH_H

#include "chompchamps.h"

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
 * Antes de esperar libera player_turn de cada jugador no bloqueado. Un
 * jugador vivo esta dormido en su propio sem_wait(player_turn[id]) y no
 * puede llegar a ver game_over -- ni, por lo tanto, terminar -- hasta que
 * el master lo habilite: sin ese post la espera se colgaria para siempre
 * cuando el juego termina por SIGTERM, que es justamente el caso en el
 * que los jugadores siguen vivos.
 *
 * view_pid debe ser el que devolvio view_spawn, o NO_VIEW_PID si no hay
 * vista configurada (ver view.h).
 *
 * Devuelve 0 en exito, -1 y errno si player_turn_release o waitpid
 * fallan.
 */
int finish_wait_children(const GameState *state, GameSync *sync, pid_t view_pid,
                          unsigned char player_count);

#endif
