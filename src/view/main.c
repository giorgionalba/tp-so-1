#include "chompchamps.h"
#include "shm.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

static int parse_ushort(const char *str, unsigned short *out) {
    char *end;
    errno = 0;
    long value = strtol(str, &end, 10);
    if (errno != 0 || end == str || *end != '\0' || value < 0 || value > USHRT_MAX) {
        return -1;
    }
    *out = (unsigned short)value;
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s <ancho> <alto>\n", argv[0]);
        return 1;
    }

    unsigned short width, height;
    if (parse_ushort(argv[1], &width) == -1 || parse_ushort(argv[2], &height) == -1) {
        fprintf(stderr, "Error: ancho y alto deben ser enteros no negativos\n");
        return 1;
    }

    GameState *state;
    if (shm_attach_state(width, height, &state) == -1) {
        perror("shm_attach_state");
        return 1;
    }

    GameSync *sync;
    if (shm_attach_sync(&sync) == -1) {
        perror("shm_attach_sync");
        shm_unmap_state(state, width, height);
        return 1;
    }

    shm_unmap_sync(sync);
    shm_unmap_state(state, width, height);
    return 0;
}
