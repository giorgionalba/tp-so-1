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

/* a + b. Unico uso: correr el deadline de timeout hacia adelante la
 * duracion exacta de una pausa (ver toggle_pause), asi que ninguno de
 * los dos operandos es negativo en la practica. */
static struct timespec timespec_add(struct timespec a, struct timespec b) {
    struct timespec result;
    result.tv_sec = a.tv_sec + b.tv_sec;
    result.tv_nsec = a.tv_nsec + b.tv_nsec;
    if (result.tv_nsec >= NSEC_PER_SEC) {
        result.tv_sec++;
        result.tv_nsec -= NSEC_PER_SEC;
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
 * error real (nunca EINTR -- eso se filtra antes, en el llamador),
 * leyendo su pipe.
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
 * Si el read() de un jugador es interrumpido por una señal (EINTR, ver
 * signals.h), no se lo trata como EOF ni error: se lo deja tal cual
 * estaba (sin avanzar *next) para que se lo vuelva a intentar despues,
 * en vez de darlo por bloqueado con una vista parcial de la situacion.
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

        if (n == -1 && errno == EINTR) {
            /* La lectura se interrumpio por SIGTERM/SIGUSR1 (ver
             * signals.h), no por EOF ni un error real: el jugador sigue
             * ahi y su byte sigue sin leer. No se toca *next -- este
             * jugador queda "todavia no atendido" para que se lo
             * vuelva a intentar (la proxima vuelta del for, si quedan
             * offsets, o el proximo barrido completo si no), en vez de
             * tratarlo como si ya hubiese fallado. */
            continue;
        }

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
 * Notifica a la vista el estado inicial, antes de procesar el primer
 * movimiento, para que el tablero recien generado se vea intacto: sin
 * esto el primer frame que recibe ya tiene una celda comida y un jugador
 * corrido de su posicion de partida. No hace falta tomar el lock de
 * escritor porque todavia no se atendio a ningun jugador, con lo cual
 * nadie mas escribe el estado. No hace nada si no hay vista configurada.
 */
static int notify_initial_state(GameSync *sync, unsigned int delay_ms, bool has_view) {
    if (!has_view) {
        return 0;
    }
    return view_sync(sync, delay_ms);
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

/*
 * Alterna state->paused (bajo el lock de escritor, para que la vista
 * nunca la vea a medio escribir) y, si hay vista, la notifica para que
 * imprima el cambio de inmediato en vez de esperar al proximo evento de
 * juego -- que con el procesamiento de movimientos congelado podria no
 * llegar nunca mientras dure la pausa.
 *
 * Al entrar en pausa guarda el instante actual en *pause_started_at. Al
 * salir, corre *deadline hacia adelante exactamente lo que duro la pausa
 * (ahora - *pause_started_at): es asi, y no evitando tocar deadline en
 * absoluto, como el timeout de inactividad queda congelado durante la
 * pausa sin necesidad de que el resto del loop sepa nada de pausas.
 *
 * Se llama una vez por cada señal SIGUSR1 nueva que resulte en un numero
 * impar de alternancias pendientes (ver signals_sigusr1_count), nunca
 * mas de una vez por vuelta del loop.
 *
 * Devuelve 0 en exito, -1 y errno si clock_gettime, state_writer_lock/
 * unlock o view_sync fallan.
 */
static int toggle_pause(GameState *state, GameSync *sync, struct timespec *deadline,
                         struct timespec *pause_started_at, unsigned int delay_ms, bool has_view) {
    struct timespec now;
    if (monotonic_now(&now) == -1) {
        return -1;
    }

    bool entering_pause = !state->paused;
    if (entering_pause) {
        *pause_started_at = now;
    } else {
        *deadline = timespec_add(*deadline, timespec_sub(now, *pause_started_at));
    }

    if (state_writer_lock(sync) == -1) {
        return -1;
    }
    state->paused = entering_pause;
    if (state_writer_unlock(sync) == -1) {
        return -1;
    }

    return has_view ? view_sync(sync, delay_ms) : 0;
}

int game_loop_run(GameState *state, GameSync *sync, PlayerPipe pipes[], unsigned char player_count,
                   unsigned int delay_ms, unsigned int timeout_sec, bool has_view) {
    unsigned char next = 0;
    unsigned long handled_sigusr1_count = 0;
    struct timespec pause_started_at = {0};

    /* Se instala aca, y no en main antes de crear los hijos, para que
     * jugadores y vista no hereden los handlers de SIGTERM/SIGUSR1 (ver
     * signals.h): no participan de este protocolo. */
    if (signals_setup() == -1) {
        return -1;
    }

    struct timespec deadline;
    if (monotonic_now(&deadline) == -1) {
        return -1;
    }
    deadline = timespec_add_sec(deadline, timeout_sec);

    /* Va despues de fijar el deadline: view_sync incluye el delay, y
     * correrlo antes se comeria parte del timeout de inactividad. */
    if (notify_initial_state(sync, delay_ms, has_view) == -1) {
        return -1;
    }

    for (;;) {
        /* Que esperar esta vuelta se decide ANTES de la seccion critica
         * de señales: son todo lecturas/calculos rapidos que no
         * necesitan proteccion, y dejarlos afuera achica al maximo la
         * ventana en la que SIGTERM/SIGUSR1 quedan bloqueadas (el
         * enunciado exige que permanezcan desbloqueadas todo el tiempo
         * salvo en la seccion critica en si, ver signals.h). */
        bool waiting_paused = state->paused;
        fd_set read_fds;
        int max_fd = -1;
        struct timespec remaining;

        if (!waiting_paused) {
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
            remaining = timespec_sub(deadline, now);
            max_fd = build_read_fds(state, pipes, player_count, &read_fds);
        }

        /* Seccion critica (ver signals.h): bloquear, chequear los
         * flags, y recien ahi llamar a pselect pasandole old_mask (la
         * mascara sin las señales bloqueadas) es lo que evita perder una
         * que llegue justo en el medio -- si ya estaba pendiente, ni
         * siquiera hace falta bloquearse a esperar. */
        sigset_t old_mask;
        if (signals_block(&old_mask) == -1) {
            return -1;
        }

        bool sigterm_pending = signals_got_sigterm();
        unsigned long sigusr1_count = signals_sigusr1_count();
        /* Un numero impar de SIGUSR1 nuevas desde la ultima vuelta
         * implica que el estado de pausa neto cambio (hay que
         * togglear), uno par que dos o mas llegaron y se cancelan entre
         * si (ver signals_sigusr1_count). */
        bool sigusr1_toggle = (sigusr1_count - handled_sigusr1_count) % 2 != 0;
        handled_sigusr1_count = sigusr1_count;

        int ready = 0;
        if (!sigterm_pending && !sigusr1_toggle) {
            /* Pausado: sin fds ni timeout (NULL, NULL) -- se bloquea
             * indefinidamente hasta que una señal lo interrumpa, sin
             * sondear los pipes de los jugadores ni consumir CPU. Sin
             * pausar: remaining acota la espera al tiempo que falta
             * para el timeout de inactividad. */
            ready = waiting_paused ? pselect(0, NULL, NULL, NULL, NULL, &old_mask)
                                    : pselect(max_fd + 1, &read_fds, NULL, NULL, &remaining, &old_mask);
        }
        int saved_errno = errno;

        /* Cierre de la seccion critica. Este desbloqueo explicito -- no
         * el que hace pselect por su cuenta al volver a bloquear antes
         * de retornar -- es necesario para no perder una señal que llego
         * mientras estaba bloqueada si pselect resolvio por una via
         * rapida sin llegar a dormirse (ver signals.h para el detalle
         * comprobado empiricamente). */
        if (signals_unblock() == -1) {
            return -1;
        }
        errno = saved_errno;

        if (sigterm_pending) {
            break;
        }
        if (sigusr1_toggle) {
            if (toggle_pause(state, sync, &deadline, &pause_started_at, delay_ms, has_view) == -1) {
                return -1;
            }
            continue;
        }

        if (waiting_paused) {
            if (ready == -1 && errno != EINTR) {
                return -1;
            }
            continue;
        }

        if (ready == -1) {
            /* EINTR: puede pasar si la señal se entrega mientras pselect
             * esta genuinamente bloqueado (en vez de via el desbloqueo
             * explicito de arriba). No es un error, hay que volver al
             * principio del loop en vez de seguir esperando con un
             * remaining que ya quedo desactualizado. */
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
