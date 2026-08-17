#ifndef CHOMPCHAMPS_H
#define CHOMPCHAMPS_H

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>
#include <semaphore.h>

#define MAX_PLAYERS 9
#define PLAYER_NAME_LEN 16
#define NUM_DIRECTIONS 8

/* Rango de recompensa de una celda libre del tablero (ver GameState.board). */
#define CELL_REWARD_MIN 1
#define CELL_REWARD_MAX 9

#define SHM_STATE_NAME "/game_state"
#define SHM_SYNC_NAME "/game_sync"

#define DEFAULT_WIDTH 10
#define DEFAULT_HEIGHT 10
#define DEFAULT_DELAY_MS 200
#define DEFAULT_TIMEOUT_SEC 10

extern const int MOVE_DX[NUM_DIRECTIONS];
extern const int MOVE_DY[NUM_DIRECTIONS];

typedef struct {
    char name[PLAYER_NAME_LEN];
    unsigned int score;
    unsigned int invalid_moves;
    unsigned int valid_moves;
    unsigned short x, y;
    pid_t pid;
    bool blocked;
} Player;

typedef struct {
    unsigned short width;
    unsigned short height;
    unsigned char player_count;
    Player players[MAX_PLAYERS];
    bool game_over;
    bool paused;
    signed char board[];
} GameState;

static inline size_t game_state_size(unsigned short width, unsigned short height) {
    return sizeof(GameState) + (size_t)width * (size_t)height * sizeof(signed char);
}

typedef struct {
    sem_t view_notify;
    sem_t view_done;
    sem_t writer_mutex;
    sem_t state_mutex;
    sem_t readers_count_mutex;
    unsigned int readers_count;
    sem_t player_turn[MAX_PLAYERS];
} GameSync;

#endif
