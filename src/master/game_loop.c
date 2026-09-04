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

#define NSEC_PER_SEC 1000000000L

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

static unsigned char count_blocked_players(const GameState *state, unsigned char player_count) {
    unsigned char count = 0;
    for (unsigned char id = 0; id < player_count; id++) {
        if (state->players[id].blocked) {
            count++;
        }
    }
    return count;
}

static int monotonic_now(struct timespec *ts) {
    return clock_gettime(CLOCK_MONOTONIC, ts) == -1 ? -1 : 0;
}

static struct timespec timespec_add_sec(struct timespec ts, unsigned int seconds) {
    ts.tv_sec += seconds;
    return ts;
}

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

static bool timespec_ge(struct timespec a, struct timespec b) {
    if (a.tv_sec != b.tv_sec) {
        return a.tv_sec > b.tv_sec;
    }
    return a.tv_nsec >= b.tv_nsec;
}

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

static int service_ready_players(GameState *state, GameSync *sync, PlayerPipe pipes[],
                                  unsigned char player_count, const fd_set *read_fds, unsigned int delay_ms,
                                  bool has_view, unsigned char *next, bool *had_valid_move) {
    *had_valid_move = false;

    for (unsigned char offset = 0; offset < player_count; offset++) {
        unsigned char id = (unsigned char)((*next + offset) % player_count);

        // read_fds es el snapshot de fds listos tomado antes de esta pasada (build_read_fds,
        // previo al pselect): un jugador puede pasar a blocked durante la pasada como efecto
        // secundario de procesar a otro (board_update_blocked_players). Rechequear blocked en
        // vivo aca perderia ese movimiento, que ya esta pendiente en el pipe.
        if (!FD_ISSET(pipes[id].read_fd, read_fds)) {
            continue;
        }

        unsigned char move;
        ssize_t n = read(pipes[id].read_fd, &move, 1);

        if (n == -1 && errno == EINTR) {
            continue;
        }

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

static int notify_initial_state(GameSync *sync, unsigned int delay_ms, bool has_view) {
    if (!has_view) {
        return 0;
    }
    return view_sync(sync, delay_ms);
}

static int notify_final_state(GameSync *sync, unsigned int delay_ms, bool has_view) {
    if (!has_view) {
        return 0;
    }
    return view_sync(sync, delay_ms);
}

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

    if (signals_setup() == -1) {
        return -1;
    }

    struct timespec deadline;
    if (monotonic_now(&deadline) == -1) {
        return -1;
    }
    deadline = timespec_add_sec(deadline, timeout_sec);

    if (notify_initial_state(sync, delay_ms, has_view) == -1) {
        return -1;
    }

    for (;;) {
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

        sigset_t old_mask;
        if (signals_block(&old_mask) == -1) {
            return -1;
        }

        bool sigterm_pending = signals_got_sigterm();
        unsigned long sigusr1_count = signals_sigusr1_count();
        bool sigusr1_toggle = (sigusr1_count - handled_sigusr1_count) % 2 != 0;
        handled_sigusr1_count = sigusr1_count;

        int ready = 0;
        if (!sigterm_pending && !sigusr1_toggle) {
            ready = waiting_paused ? pselect(0, NULL, NULL, NULL, NULL, &old_mask)
                                    : pselect(max_fd + 1, &read_fds, NULL, NULL, &remaining, &old_mask);
        }
        int saved_errno = errno;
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
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (ready == 0) {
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
