#include "player_turn.h"

int player_turn_release(GameSync *sync, unsigned char player_id) {
    return sem_post(&sync->player_turn[player_id]);
}
