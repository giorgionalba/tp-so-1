#include "game_loop.h"

#include "board.h"
#include "player_turn.h"
#include "signals.h"
#include "view_sync.h"

#include "sync.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>

/* Nanosegundos por segundo, para la aritmetica de struct timespec. */
#define NSEC_PER_SEC 1000000000L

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
 * Cuenta cuantos jugadores estan marcados como bloqueados. Se recalcula
 * cada vuelta en vez de mantenerse como contador incremental porque
 * state->players[id].blocked ahora se puede volver true desde dos
 * lugares distintos (EOF en handle_player_gone, o quedarse sin movidas
 * en board_update_blocked_players) -- un contador aparte se desincroniza
 * facil si se olvida incrementarlo en alguno de los dos. El costo de
 * recorrer hasta MAX_PLAYERS jugadores en cada vuelta es insignificante.
 */
static unsigned char count_blocked_players(const GameState *state, unsigned char player_count) {
    unsigned char count = 0;
    for (unsigned char id = 0; id < player_count; id++) {
        if (state->players[id].blocked) {
            count++;
        }
    }
    return count;
}

/* Envuelve clock_gettime(CLOCK_MONOTONIC, ...): inmune a ajustes del
 * reloj de pared, que es lo que corresponde para medir un intervalo
 * (el timeout de inactividad) en vez de una fecha. */
static int monotonic_now(struct timespec *ts) {
    return clock_gettime(CLOCK_MONOTONIC, ts) == -1 ? -1 : 0;
}

static struct timespec timespec_add_sec(struct timespec ts, unsigned int seconds) {
    ts.tv_sec += seconds;
    return ts;
}

/* a - b, asumiendo a >= b (el unico caso en que se usa aca: "deadline" -
 * "ahora", ya despues de comprobar que todavia no se llego). */
static struct timespec timespec_sub(struct timespec a, struct timespec b) {
    struct timespec result;
    result.tv_sec = a.tv_sec - b.tv_sec;
    result.tv_nsec = a.tv_nsec - b.tv_nsec;
    if (result.tv_nsec < 0) {
        result.tv_sec--;
        result.tv_nsec += NSEC_PER_SEC;
    }
    return result;
}

/* true si a >= b. */
static bool timespec_ge(struct timespec a, struct timespec b) {
    if (a.tv_sec != b.tv_sec) {
        return a.tv_sec > b.tv_sec;
    }
    return a.tv_nsec >= b.tv_nsec;
}

/*
 * Procesa una solicitud de movimiento ya leida (move) del jugador id:
 * la valida y aplica bajo el lock de escritor -- y si resulto valida,
 * recalcula ahi mismo, bajo el mismo lock, que jugadores se quedaron sin
 * movidas (board_update_blocked_players), para que el tablero y los
 * bloqueos que dependen de el se publiquen de forma atomica --, libera
 * su player_turn y, si corresponde, notifica a la vista.
 *
 * Deja en *valid si el movimiento fue valido, para que el caller resetee
 * el timer de timeout.
 *
 * Devuelve 0 en exito, -1 y errno si alguna operacion subyacente falla.
 */
static int handle_move_request(GameState *state, GameSync *sync, unsigned char id, unsigned char move,
                                unsigned char player_count, unsigned int delay_ms, bool has_view,
                                bool *valid) {
    if (state_writer_lock(sync) == -1) {
        return -1;
    }

    *valid = board_apply_move(state, id, move);
    if (*valid) {
        board_update_blocked_players(state, player_count);
    }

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
 * Registra que el jugador id ya no esta disponible: llego EOF, o un
 * error, leyendo su pipe.
 *
 * Marca state->players[id].blocked bajo el lock de escritor (no puede
 * moverse, no hay nadie del otro lado que le mande una solicitud), deja
 * constancia explicita del evento en stderr, cierra su extremo de
 * lectura (pipes_close_read, ver pipes.h) -- que ademas de liberar el
 * descriptor deja pipes[id].read_fd en -1, la marca de que el proceso
 * ya termino, distinta de players[id].blocked (ver board.h: un jugador
 * puede quedar sin movidas validas con su proceso todavia vivo) -- y
 * notifica a la vista.
 *
 * Un error de lectura (read_failed = true) se trata igual que un EOF
 * limpio en vez de abortar todo el loop: que falle la lectura de un
 * jugador puntual no tiene por que tirar abajo la partida para el resto.
 * read_errno es el errno capturado en el momento del read() que fallo
 * (0 si fue un EOF limpio), para no depender de que errno siga vigente
 * despues de las llamadas intermedias.
 *
 * Devuelve 0 en exito, -1 y errno si state_writer_lock/unlock o
 * view_sync fallan.
 */
static int handle_player_gone(GameState *state, GameSync *sync, PlayerPipe pipes[], unsigned char id,
                               bool read_failed, int read_errno, unsigned int delay_ms, bool has_view) {
    if (state_writer_lock(sync) == -1) {
        return -1;
    }
    state->players[id].blocked = true;
    if (state_writer_unlock(sync) == -1) {
        return -1;
    }

    if (read_failed) {
        fprintf(stderr, "Player %s (%u) blocked: read error on pipe (%s)\n", state->players[id].name,
                (unsigned int)id, strerror(read_errno));
    } else {
        fprintf(stderr, "Player %s (%u) blocked: pipe closed (EOF)\n", state->players[id].name,
                (unsigned int)id);
    }

    pipes_close_read(pipes, id);

    if (has_view && view_sync(sync, delay_ms) == -1) {
        return -1;
    }

    return 0;
}

/*
 * Atiende, en orden circular a partir de *next, a los jugadores cuyo fd
 * quedo marcado en read_fds. Actualiza *next para que la proxima vuelta
 * retome desde el siguiente al ultimo atendido (politica round-robin
 * sin sesgo hacia el jugador 0), y deja en *had_valid_move si se proceso
 * al menos un movimiento valido en esta vuelta.
 *
 * Devuelve 0 en exito, -1 y errno si alguna operacion subyacente falla.
 */
static int service_ready_players(GameState *state, GameSync *sync, PlayerPipe pipes[],
                                  unsigned char player_count, const fd_set *read_fds, unsigned int delay_ms,
                                  bool has_view, unsigned char *next, bool *had_valid_move) {
    *had_valid_move = false;

    for (unsigned char offset = 0; offset < player_count; offset++) {
        unsigned char id = (unsigned char)((*next + offset) % player_count);

        /* Se rechequea blocked aca (no solo al armar read_fds al
         * principio de la vuelta): un jugador anterior en este mismo
         * barrido puede haber dejado a este sin movidas (ver
         * board_update_blocked_players), y en ese caso conviene
         * descartar su solicitud -- fue decidida con una vista del
         * tablero que ya quedo vieja -- en vez de procesarla. */
        if (state->players[id].blocked || !FD_ISSET(pipes[id].read_fd, read_fds)) {
            continue;
        }

        unsigned char move;
        ssize_t n = read(pipes[id].read_fd, &move, 1);

        /* Se "consumio" el turno de este jugador (se proceso su
         * solicitud, o se detecto que ya no tiene una): la proxima
         * vuelta arranca del siguiente, nunca de nuevo desde 0. */
        *next = (unsigned char)((id + 1) % player_count);

        if (n <= 0) {
            int read_errno = (n == -1) ? errno : 0;
            if (handle_player_gone(state, sync, pipes, id, n == -1, read_errno, delay_ms, has_view) == -1) {
                return -1;
            }
            continue;
        }

        bool valid;
        if (handle_move_request(state, sync, id, move, player_count, delay_ms, has_view, &valid) == -1) {
            return -1;
        }
        if (valid) {
            *had_valid_move = true;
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
                   unsigned int delay_ms, unsigned int timeout_sec, bool has_view) {
    unsigned char next = 0;

    /* Se instala aca, y no en main antes de crear los hijos, para que
     * jugadores y vista no hereden SIGTERM bloqueada (ver signals.h). */
    sigset_t pselect_mask;
    if (signals_setup_sigterm(&pselect_mask) == -1) {
        return -1;
    }

    struct timespec deadline;
    if (monotonic_now(&deadline) == -1) {
        return -1;
    }
    deadline = timespec_add_sec(deadline, timeout_sec);

    for (;;) {
        if (signals_got_sigterm()) {
            break;
        }
        if (count_blocked_players(state, player_count) == player_count) {
            break;
        }

        struct timespec now;
        if (monotonic_now(&now) == -1) {
            return -1;
        }
        if (timespec_ge(now, deadline)) {
            break;
        }
        struct timespec remaining = timespec_sub(deadline, now);

        fd_set read_fds;
        int max_fd = build_read_fds(state, pipes, player_count, &read_fds);

        /* SIGTERM esta bloqueada fuera de este pselect: pasarle la
         * mascara sin ella hace que solo pueda llegar mientras esperamos
         * aca adentro, sin ventana de carrera contra el chequeo del flag
         * al principio de esta vuelta (ver signals.h). remaining acota
         * la espera al tiempo que falta para el timeout de inactividad. */
        int ready = pselect(max_fd + 1, &read_fds, NULL, NULL, &remaining, &pselect_mask);
        if (ready == -1) {
            /* EINTR: llego SIGTERM. No es un error, hay que volver al
             * principio del loop para que corte de forma ordenada. */
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (ready == 0) {
            /* pselect agoto remaining sin actividad: mismo motivo que el
             * chequeo de arriba (timeout sin movimientos validos),
             * redundante -- la proxima vuelta lo hubiera detectado
             * igual -- pero evita depender de que efectivamente haya
             * una proxima vuelta. */
            break;
        }

        bool had_valid_move;
        if (service_ready_players(state, sync, pipes, player_count, &read_fds, delay_ms, has_view, &next,
                                   &had_valid_move) == -1) {
            return -1;
        }

        if (had_valid_move) {
            if (monotonic_now(&deadline) == -1) {
                return -1;
            }
            deadline = timespec_add_sec(deadline, timeout_sec);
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
