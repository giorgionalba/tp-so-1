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

int main(int argc, char *argv[]) {
    MasterConfig config;
    if (parse_master_args(argc, argv, &config) == -1) {
        return EXIT_FAILURE;
    }

    GameState *state;
    if (shm_create_state(config.width, config.height, &state) == -1) {
        perror("shm_create_state");
        return EXIT_FAILURE;
    }

    GameSync *sync;
    if (shm_create_sync(&sync) == -1) {
        perror("shm_create_sync");
        shm_unmap_state(state, config.width, config.height);
        shm_destroy_state();
        return EXIT_FAILURE;
    }

    if (sync_init(sync) == -1) {
        perror("sync_init");
        shm_unmap_sync(sync);
        shm_destroy_sync();
        shm_unmap_state(state, config.width, config.height);
        shm_destroy_state();
        return EXIT_FAILURE;
    }

    state->width = config.width;
    state->height = config.height;
    state->player_count = (unsigned char)config.player_count;
    players_init_names(state, config.player_paths, state->player_count);
    board_generate_rewards(state, config.seed);
    board_place_players(state, state->player_count);

    PlayerPipe pipes[MAX_PLAYERS];
    if (pipes_create(pipes, state->player_count) == -1) {
        perror("pipes_create");
        sync_destroy(sync);
        shm_unmap_sync(sync);
        shm_destroy_sync();
        shm_unmap_state(state, config.width, config.height);
        shm_destroy_state();
        return EXIT_FAILURE;
    }

    if (players_spawn(state, config.player_paths, pipes, state->player_count) == -1) {
        perror("players_spawn");
        pipes_close_all(pipes, state->player_count);
        sync_destroy(sync);
        shm_unmap_sync(sync);
        shm_destroy_sync();
        shm_unmap_state(state, config.width, config.height);
        shm_destroy_state();
        return EXIT_FAILURE;
    }

    pid_t view_pid = NO_VIEW_PID;
    if (config.view_path != NULL &&
        view_spawn(config.view_path, state->width, state->height, pipes, state->player_count, &view_pid) ==
            -1) {
        perror("view_spawn");
        players_kill_all(state, state->player_count);
        pipes_close_all(pipes, state->player_count);
        sync_destroy(sync);
        shm_unmap_sync(sync);
        shm_destroy_sync();
        shm_unmap_state(state, config.width, config.height);
        shm_destroy_state();
        return EXIT_FAILURE;
    }

    if (game_loop_run(state, sync, pipes, state->player_count, config.delay_ms, config.timeout_sec,
                       config.view_path != NULL) == -1) {
        perror("game_loop_run");
        players_kill_all(state, state->player_count);
        pipes_close_all(pipes, state->player_count);
        sync_destroy(sync);
        shm_unmap_sync(sync);
        shm_destroy_sync();
        shm_unmap_state(state, config.width, config.height);
        shm_destroy_state();
        return EXIT_FAILURE;
    }

    /* Un error aca no saltea la liberacion de recursos: los hijos ya
     * terminaron o estan terminando, y dejar la memoria compartida y los
     * semaforos colgados obligaria a limpiarlos a mano antes de la
     * proxima partida. */
    int finish_result = finish_wait_children(state, sync, pipes, view_pid, state->player_count);
    if (finish_result == -1) {
        perror("finish_wait_children");
    }

    pipes_close_all(pipes, state->player_count);
    sync_destroy(sync);
    shm_unmap_sync(sync);
    shm_destroy_sync();
    shm_unmap_state(state, config.width, config.height);
    shm_destroy_state();

    return finish_result == -1 ? EXIT_FAILURE : EXIT_SUCCESS;
}
