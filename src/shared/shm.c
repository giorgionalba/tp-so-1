#include "shm.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/* Permisos del objeto de memoria compartida: rw solo para el owner. */
#define SHM_FILE_MODE 0600

/*
 * Abre (creando o no) la memoria compartida `name`, la trunca a `size`
 * cuando corresponde crearla, y la mapea. Encapsula la secuencia
 * shm_open + ftruncate + mmap que se repite para ambas memorias
 * compartidas, en modo creador y en modo "solo conectarse".
 *
 * En caso de error en cualquier paso, deshace lo que ya se hizo
 * (close del fd, shm_unlink si fue el creador) y preserva el errno
 * original para que el caller pueda reportarlo con perror/strerror.
 */
static int shm_map(const char *name, size_t size, int create, void **out) {
    int flags = create ? (O_CREAT | O_EXCL | O_RDWR) : O_RDWR;
    int fd = shm_open(name, flags, SHM_FILE_MODE);
    if (fd == -1) {
        return -1;
    }

    if (create && ftruncate(fd, (off_t)size) == -1) {
        int saved_errno = errno;
        close(fd);
        shm_unlink(name);
        errno = saved_errno;
        return -1;
    }

    void *addr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    int saved_errno = errno;
    close(fd); /* una vez mapeado, el fd ya no hace falta */
    if (addr == MAP_FAILED) {
        if (create) {
            shm_unlink(name);
        }
        errno = saved_errno;
        return -1;
    }

    *out = addr;
    return 0;
}

int shm_create_state(unsigned short width, unsigned short height, GameState **state) {
    size_t size = game_state_size(width, height);
    void *addr;
    if (shm_map(SHM_STATE_NAME, size, 1, &addr) == -1) {
        return -1;
    }
    memset(addr, 0, size);
    *state = (GameState *)addr;
    return 0;
}

int shm_create_sync(GameSync **sync) {
    void *addr;
    if (shm_map(SHM_SYNC_NAME, sizeof(GameSync), 1, &addr) == -1) {
        return -1;
    }
    *sync = (GameSync *)addr;
    return 0;
}

int shm_attach_state(unsigned short width, unsigned short height, GameState **state) {
    size_t size = game_state_size(width, height);
    void *addr;
    if (shm_map(SHM_STATE_NAME, size, 0, &addr) == -1) {
        return -1;
    }
    *state = (GameState *)addr;
    return 0;
}

int shm_attach_sync(GameSync **sync) {
    void *addr;
    if (shm_map(SHM_SYNC_NAME, sizeof(GameSync), 0, &addr) == -1) {
        return -1;
    }
    *sync = (GameSync *)addr;
    return 0;
}

void shm_unmap_state(GameState *state, unsigned short width, unsigned short height) {
    if (state != NULL) {
        munmap(state, game_state_size(width, height));
    }
}

void shm_unmap_sync(GameSync *sync) {
    if (sync != NULL) {
        munmap(sync, sizeof(GameSync));
    }
}

void shm_destroy_state(void) {
    shm_unlink(SHM_STATE_NAME);
}

void shm_destroy_sync(void) {
    shm_unlink(SHM_SYNC_NAME);
}
