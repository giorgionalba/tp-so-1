#ifndef CONFIG_H
#define CONFIG_H

#include "chompchamps.h"

typedef struct {
    unsigned short width;
    unsigned short height;
    unsigned int delay_ms;
    unsigned int timeout_sec;
    unsigned int seed;
    const char *view_path;
    const char *player_paths[MAX_PLAYERS];
    unsigned char player_count;
} MasterConfig;

int parse_master_args(int argc, char *argv[], MasterConfig *config);

#endif
