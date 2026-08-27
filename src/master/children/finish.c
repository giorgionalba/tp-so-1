#include "finish.h"

#include "../player_turn.h"
#include "view.h"

#include <errno.h>
#include <stdio.h>
#include <string.h> /* strsignal */
#include <sys/wait.h>

/*
 * Tamaño del buffer donde se arma la descripcion de como termino un hijo
 * ("exited (N)" o "signaled (N: descripcion)"). Holgado para cualquier
 * texto que devuelva strsignal; de todas formas se arma con snprintf, que
 * trunca en vez de desbordar.
 */
#define EXIT_DESCRIPTION_LEN 64

/*
 * Habilita a cada jugador cuyo proceso todavia no confirmo haber
 * terminado a dar una ultima vuelta de su loop para que vea game_over y
 * termine por su cuenta (ver finish.h). Se guia por pipes[id].read_fd
 * (-1 una vez que el master vio EOF en ese pipe), no por
 * state->players[id].blocked: ese flag puede estar en true con el
 * proceso todavia vivo (se quedo sin movidas posibles, ver
 * board_update_blocked_players), y ese jugador tambien necesita el post
 * para salir de su sem_wait(player_turn[id]).
 *
 * Devuelve 0 en exito, -1 y errno si sem_post falla.
 */
static int release_live_players(const PlayerPipe pipes[], GameSync *sync, unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        if (pipes[id].read_fd == -1) {
            continue;
        }
        if (player_turn_release(sync, id) == -1) {
            return -1;
        }
    }

    return 0;
}

/*
 * Espera a que termine el proceso `pid`, dejando su estado de
 * terminacion en *status.
 *
 * El reintento ante EINTR es por prolijidad, no por un caso conocido: los
 * handlers del master se instalan sin SA_RESTART a proposito (ver
 * signals.h), asi que cualquier señal que llegue durante esta espera la
 * cortaria a mitad de camino y perderiamos al hijo.
 *
 * Devuelve 0 en exito, -1 y errno si waitpid falla.
 */
static int wait_child(pid_t pid, int *status) {
    pid_t waited;
    do {
        waited = waitpid(pid, status, 0);
    } while (waited == -1 && errno == EINTR);

    return waited == -1 ? -1 : 0;
}

/*
 * Escribe en `buffer` como termino un hijo, en el mismo formato que usa
 * el master de referencia. Solo hay dos casos posibles porque se espera
 * con waitpid sin WUNTRACED ni WCONTINUED: un hijo detenido o reanudado
 * no se reporta, asi que si no lo termino una señal fue por exit.
 */
static void format_exit_description(int status, char *buffer, size_t size) {
    if (WIFSIGNALED(status)) {
        int signum = WTERMSIG(status);
        snprintf(buffer, size, "signaled (%d: %s)", signum, strsignal(signum));
        return;
    }

    snprintf(buffer, size, "exited (%d)", WEXITSTATUS(status));
}

/*
 * Espera a la vista e imprime como termino. No hace nada si no hay vista
 * configurada.
 *
 * Devuelve 0 en exito, -1 y errno si waitpid falla.
 */
static int wait_view(pid_t view_pid) {
    if (view_pid == NO_VIEW_PID) {
        return 0;
    }

    int status;
    if (wait_child(view_pid, &status) == -1) {
        return -1;
    }

    char description[EXIT_DESCRIPTION_LEN];
    format_exit_description(status, description, sizeof(description));
    printf("View %s\n", description);

    return 0;
}

/*
 * Espera a los primeros player_count jugadores e imprime, por cada uno,
 * como termino y su puntaje, cantidad de movimientos validos e invalidos.
 *
 * Lee el estado sin tomar el lock de lectura a proposito: el master es su
 * unico escritor y ya termino de escribirlo (game_over quedo publicado
 * antes de llamar aca), de modo que no hay nadie que pueda modificarlo
 * mientras se imprime.
 *
 * Devuelve 0 en exito, -1 y errno si waitpid falla.
 */
static int wait_players(const GameState *state, unsigned char player_count) {
    for (unsigned char id = 0; id < player_count; id++) {
        const Player *player = &state->players[id];

        int status;
        if (wait_child(player->pid, &status) == -1) {
            return -1;
        }

        char description[EXIT_DESCRIPTION_LEN];
        format_exit_description(status, description, sizeof(description));
        printf("Player %s (%u) %s with a score of %u / %u / %u\n", player->name, (unsigned int)id,
               description, player->score, player->valid_moves, player->invalid_moves);
    }

    return 0;
}

int finish_wait_children(const GameState *state, GameSync *sync, const PlayerPipe pipes[], pid_t view_pid,
                          unsigned char player_count) {
    if (release_live_players(pipes, sync, player_count) == -1) {
        return -1;
    }

    /* La vista primero, igual que el master de referencia: ya imprimio el
     * estado final (ver game_loop_run) y esta terminando, mientras que los
     * jugadores recien ahora se estan enterando de que el juego termino. */
    if (wait_view(view_pid) == -1) {
        return -1;
    }

    return wait_players(state, player_count);
}