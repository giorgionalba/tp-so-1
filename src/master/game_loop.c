#include "game_loop.h"

#include "board.h"
#include "player_turn.h"
#include "signals.h"
#include "view_sync.h"

#include "sync.h"

#include <errno.h>
#include <sys/select.h>
#include <unistd.h>

/*
 * Arma el fd_set con los pipes de los jugadores todavia no bloqueados, y
 * devuelve el mayor fd incluido (-1 si no quedo ninguno), tal como lo
 * espera el primer argumento de pselect.
 */
static int build_read_fds(const GameState *state, const PlayerPipe pipes[], unsigned char player_count,
                           fd_set *read_fds) {
    FD_ZERO(read_fds);
    int max_fd = -1;

    for (unsigned char id = 0; id < player_count; id++) {
        if (state->players[id].blocked) {
            continue;
        }
        FD_SET(pipes[id].read_fd, read_fds);
        if (pipes[id].read_fd > max_fd) {
            max_fd = pipes[id].read_fd;
        }
    }

    return max_fd;
}

/*
 * Procesa una solicitud de movimiento ya leida (move) del jugador id:
 * la valida y aplica bajo el lock de escritor, libera su player_turn y,
 * si corresponde, notifica a la vista.
 *
 * Devuelve 0 en exito, -1 y errno si alguna operacion subyacente falla.
 */
static int handle_move_request(GameState *state, GameSync *sync, unsigned char id, unsigned char move,
                                unsigned int delay_ms, bool has_view) {
    if (state_writer_lock(sync) == -1) {
        return -1;
    }

    board_apply_move(state, id, move);

    if (state_writer_unlock(sync) == -1) {
        return -1;
    }

    if (player_turn_release(sync, id) == -1) {
        return -1;
    }

    if (has_view && view_sync(sync, delay_ms) == -1) {
        return -1;
    }

    return 0;
}

/*
 * Atiende, en orden circular a partir de *next, a los jugadores cuyo fd
 * quedo marcado en read_fds. Actualiza *next para que la proxima vuelta
 * retome desde el siguiente al ultimo atendido (politica round-robin
 * sin sesgo hacia el jugador 0), y *blocked_count cuando detecta un EOF.
 *
 * Devuelve 0 en exito, -1 y errno si alguna operacion subyacente falla.
 */
static int service_ready_players(GameState *state, GameSync *sync, PlayerPipe pipes[],
                                  unsigned char player_count, const fd_set *read_fds, unsigned int delay_ms,
                                  bool has_view, unsigned char *next, unsigned char *blocked_count) {
    for (unsigned char offset = 0; offset < player_count; offset++) {
        unsigned char id = (unsigned char)((*next + offset) % player_count);

        if (state->players[id].blocked || !FD_ISSET(pipes[id].read_fd, read_fds)) {
            continue;
        }

        unsigned char move;
        ssize_t n = read(pipes[id].read_fd, &move, 1);
        if (n == -1) {
            return -1;
        }

        /* Se "consumio" el turno de este jugador (se proceso su
         * solicitud o se detecto que ya no tiene una): la proxima vuelta
         * arranca del siguiente, nunca de nuevo desde 0. */
        *next = (unsigned char)((id + 1) % player_count);

        if (n == 0) {
            state->players[id].blocked = true;
            (*blocked_count)++;
            continue;
        }

        if (handle_move_request(state, sync, id, move, delay_ms, has_view) == -1) {
            return -1;
        }
    }

    return 0;
}

/*
 * Notifica a la vista el estado final (game_over ya en true) para que
 * imprima y termine su propio loop (ver view/loop.c). No hace nada si no
 * hay vista configurada.
 */
static int notify_final_state(GameSync *sync, unsigned int delay_ms, bool has_view) {
    if (!has_view) {
        return 0;
    }
    return view_sync(sync, delay_ms);
}

int game_loop_run(GameState *state, GameSync *sync, PlayerPipe pipes[], unsigned char player_count,
                   unsigned int delay_ms, bool has_view) {
    unsigned char next = 0;
    unsigned char blocked_count = 0;

    for (unsigned char id = 0; id < player_count; id++) {
        if (state->players[id].blocked) {
            blocked_count++;
        }
    }

    /* Se instala aca, y no en main antes de crear los hijos, para que
     * jugadores y vista no hereden SIGTERM bloqueada (ver signals.h). */
    sigset_t pselect_mask;
    if (signals_setup_sigterm(&pselect_mask) == -1) {
        return -1;
    }

    while (blocked_count < player_count && !signals_got_sigterm()) {
        fd_set read_fds;
        int max_fd = build_read_fds(state, pipes, player_count, &read_fds);

        /* SIGTERM esta bloqueada fuera de este pselect: pasarle la
         * mascara sin ella hace que solo pueda llegar mientras esperamos
         * aca adentro, sin ventana de carrera contra el chequeo del flag
         * en la condicion del while (ver signals.h). */
        int ready = pselect(max_fd + 1, &read_fds, NULL, NULL, NULL, &pselect_mask);
        if (ready == -1) {
            /* EINTR: llego SIGTERM. No es un error, hay que volver a la
             * condicion del while para que corte el loop de forma
             * ordenada. */
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (service_ready_players(state, sync, pipes, player_count, &read_fds, delay_ms, has_view, &next,
                                   &blocked_count) == -1) {
            return -1;
        }
    }

    if (state_writer_lock(sync) == -1) {
        return -1;
    }
    state->game_over = true;
    if (state_writer_unlock(sync) == -1) {
        return -1;
    }

    return notify_final_state(sync, delay_ms, has_view);
}
