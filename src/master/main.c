// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "board.h"
#include "config.h"
#include "game_loop.h"
#include "children/finish.h"
#include "children/pipes.h"
#include "children/players.h"
#include "children/view.h"

#include "shm.h"
#include "sync.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * Etapas de la inicializacion del master, en orden. Cada una deja vivos los
 * recursos de las anteriores mas los propios, asi que nombran hasta donde llego
 * el arranque cuando algo falla.
 */
typedef enum {
    STAGE_STATE_SHM,  /* shm del estado creada y mapeada */
    STAGE_SYNC_SHM,   /* + shm de sincronizacion */
    STAGE_SYNC_SEMS,  /* + semaforos inicializados */
    STAGE_PIPES,      /* + pipes de los jugadores */
    STAGE_CHILDREN    /* + hijos forkeados */
} MasterStage;

/*
 * Libera en cascada desde la etapa alcanzada hasta la primera. Tener el orden
 * escrito una sola vez es el punto: antes cada camino de error repetia su
 * prefijo de la secuencia, y sumar un paso obligaba a revisar los siete.
 */
static void master_teardown(MasterStage stage, const MasterConfig *config, GameState *state,
                             GameSync *sync, PlayerPipe pipes[], pid_t view_pid) {
    switch (stage) {
        case STAGE_CHILDREN:
            finish_abort_children(state, sync, pipes, view_pid, state->player_count);
            /* fall through */
        case STAGE_PIPES:
            pipes_close_all(pipes, state->player_count);
            /* fall through */
        case STAGE_SYNC_SEMS:
            sync_destroy(sync);
            /* fall through */
        case STAGE_SYNC_SHM:
            shm_unmap_sync(sync);
            shm_unlink_sync();
            /* fall through */
        case STAGE_STATE_SHM:
            shm_unmap_state(state, config->width, config->height);
            shm_unlink_state();
            break;
    }
}

int main(int argc, char *argv[]) {
    MasterConfig config;
    if (parse_master_args(argc, argv, &config) == -1) {
        return EXIT_FAILURE;
    }

    GameState *state = NULL;
    GameSync *sync = NULL;
    PlayerPipe pipes[MAX_PLAYERS];
    pid_t view_pid = NO_VIEW_PID;

    if (shm_create_state(config.width, config.height, &state) == -1) {
        perror("shm_create_state");
        return EXIT_FAILURE;
    }

    if (shm_create_sync(&sync) == -1) {
        perror("shm_create_sync");
        master_teardown(STAGE_STATE_SHM, &config, state, sync, pipes, view_pid);
        return EXIT_FAILURE;
    }

    if (sync_init(sync) == -1) {
        perror("sync_init");
        master_teardown(STAGE_SYNC_SHM, &config, state, sync, pipes, view_pid);
        return EXIT_FAILURE;
    }

    state->width = config.width;
    state->height = config.height;
    state->player_count = config.player_count;
    players_init_names(state, config.player_paths, state->player_count);
    board_generate_rewards(state, config.seed);
    board_place_players(state, state->player_count);

    if (pipes_create(pipes, state->player_count) == -1) {
        perror("pipes_create");
        master_teardown(STAGE_SYNC_SEMS, &config, state, sync, pipes, view_pid);
        return EXIT_FAILURE;
    }

    if (players_spawn(state, sync, config.player_paths, pipes, state->player_count) == -1) {
        perror("players_spawn");
        /*
         * players_spawn ya cosecho a los hijos que habia alcanzado a crear, asi
         * que aca no quedan procesos vivos: se entra por PIPES, no por CHILDREN.
         */
        master_teardown(STAGE_PIPES, &config, state, sync, pipes, view_pid);
        return EXIT_FAILURE;
    }

    if (config.view_path != NULL &&
        view_spawn(config.view_path, state->width, state->height, pipes, state->player_count, &view_pid) ==
            -1) {
        perror("view_spawn");
        master_teardown(STAGE_CHILDREN, &config, state, sync, pipes, view_pid);
        return EXIT_FAILURE;
    }

    if (game_loop_run(state, sync, pipes, state->player_count, config.delay_ms, config.timeout_sec,
                       view_pid) == -1) {
        perror("game_loop_run");
        master_teardown(STAGE_CHILDREN, &config, state, sync, pipes, view_pid);
        return EXIT_FAILURE;
    }

    int finish_result = finish_wait_children(state, sync, pipes, view_pid, state->player_count);
    if (finish_result == -1) {
        perror("finish_wait_children");
    }

    master_teardown(STAGE_PIPES, &config, state, sync, pipes, view_pid);

    return finish_result == -1 ? EXIT_FAILURE : EXIT_SUCCESS;
}
