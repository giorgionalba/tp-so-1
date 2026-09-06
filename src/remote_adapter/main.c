#include "adapter_loop.h"
#include "args.h"
#include "chompchamps.h"
#include "net.h"
#include "protocol.h"
#include "remote_provider.h"
#include "shm.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

/* Deja lista la conexion con el remote_player: escucha en el puerto que le
 * corresponde a este id, espera a que se conecte y le manda el handshake.
 * Devuelve el fd de la conexion, o -1. */
static int connect_to_remote_player(unsigned short width, unsigned short height, unsigned char id) {
    unsigned short port = protocol_port_for_id(id);

    int listen_fd = net_listen(port);
    if (listen_fd == -1) {
        fprintf(stderr, "remote_adapter: no se pudo escuchar en el puerto %hu (%s)\n", port,
                strerror(errno));
        return -1;
    }

    fprintf(stderr, "remote_adapter: jugador %u esperando al remote_player en el puerto %hu\n",
            (unsigned int)id, port);

    unsigned int accept_timeout = protocol_accept_timeout_sec();
    int fd = net_accept(listen_fd, accept_timeout);
    int saved_errno = errno;
    /* Un solo remote_player por adapter: una vez aceptado, el socket de
     * escucha no hace falta mas. */
    net_close(listen_fd);
    if (fd == -1) {
        if (saved_errno == ETIMEDOUT) {
            fprintf(stderr, "remote_adapter: jugador %u sin remote_player tras %u segundos, termina\n",
                    (unsigned int)id, accept_timeout);
        } else {
            fprintf(stderr, "remote_adapter: fallo el accept (%s)\n", strerror(saved_errno));
        }
        return -1;
    }

    RemoteHandshake handshake = {.width = width, .height = height, .id = id};
    if (protocol_send_handshake(fd, &handshake) == -1) {
        fprintf(stderr, "remote_adapter: no se pudo enviar el handshake (%s)\n", strerror(errno));
        net_close(fd);
        return -1;
    }

    fprintf(stderr, "remote_adapter: jugador %u conectado\n", (unsigned int)id);
    return fd;
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Uso: %s <ancho> <alto> <id>\n", argv[0]);
        return 1;
    }

    unsigned short width, height, id;
    if (parse_ushort(argv[1], &width) == -1 || parse_ushort(argv[2], &height) == -1 ||
        parse_ushort(argv[3], &id) == -1) {
        fprintf(stderr, "Error: ancho, alto e id deben ser enteros no negativos\n");
        return 1;
    }

    if (id >= MAX_PLAYERS) {
        fprintf(stderr, "Error: id debe estar entre 0 y %d\n", MAX_PLAYERS - 1);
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

    int fd = connect_to_remote_player(width, height, (unsigned char)id);
    if (fd == -1) {
        shm_unmap_sync(sync);
        shm_unmap_state(state, width, height);
        return 1;
    }

    RemoteProvider remote = {.fd = fd};
    MoveProvider provider = remote_provider_make(&remote);

    int result = adapter_run(state, sync, (unsigned char)id, width, height, &provider);
    if (result == -1) {
        perror("adapter_run");
    }

    net_close(fd);
    shm_unmap_sync(sync);
    shm_unmap_state(state, width, height);
    return result == -1 ? 1 : 0;
}
