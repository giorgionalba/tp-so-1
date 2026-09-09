// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "args.h"
#include "chompchamps.h"
#include "screen.h"
#include "view_loop.h"
#include "shm.h"

#include <stdio.h>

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

    int result = screen_open(state);
    if (result == 0) {
        result = view_loop_run(state, sync);
    }

    /* La partida termino: se deja el ultimo frame a la vista hasta que el
     * usuario apriete una tecla, porque al cerrar ncurses la terminal
     * vuelve a como estaba y el tablero desaparece. */
    if (result == 0) {
        screen_wait_for_key();
    }
    screen_close();

    /* El error se reporta recien despues de cerrar ncurses: mientras esta
     * activo se queda con la pantalla y el mensaje no se veria. */
    if (result == -1) {
        perror("view");
    }

    shm_unmap_sync(sync);
    shm_unmap_state(state, width, height);
    return result == -1 ? 1 : 0;
}
