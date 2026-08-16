#include "config.h"

#include <stdlib.h>

int main(int argc, char *argv[]) {
    MasterConfig config;
    if (parse_master_args(argc, argv, &config) == -1) {
        return EXIT_FAILURE;
    }

    /* TODO: resto de la logica del master (memorias compartidas, pipes,
     * creacion de procesos, loop principal, senales). */

    return EXIT_SUCCESS;
}
