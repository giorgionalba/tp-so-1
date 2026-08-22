#include "shm.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/*
 * Permisos con los que el master crea cada memoria compartida. Son los
 * mismos que usa el master de referencia (spec/ChompChamps), que lanza cada
 * view/player bajo un UID distinto del suyo: el acceso de los hijos pasa por
 * los bits de grupo, no por los de owner.
 *
 * El estado queda de solo lectura para el grupo porque solo el master lo
 * escribe; la sincronizacion necesita escritura para que view y jugadores
 * puedan operar los semaforos.
 */
#define SHM_STATE_MODE 0640
#define SHM_SYNC_MODE 0660

/*
 * Abre (creando o no) la memoria compartida `name`, la trunca a `size`
 * cuando corresponde crearla, y la mapea. Encapsula la secuencia
 * shm_open + ftruncate + mmap que se repite para ambas memorias
 * compartidas, en modo creador y en modo "solo conectarse".
 *
 * `open_flags` decide ambas cosas: si se crea (O_CREAT) y con que acceso se
 * abre. `mode` solo se usa al crear, y `prot` debe ser coherente con el
 * acceso pedido (mapear PROT_WRITE sobre un fd O_RDONLY falla con EACCES).
 *
 * En caso de error en cualquier paso, deshace lo que ya se hizo
 * (close del fd, shm_unlink si fue el creador) y preserva el errno
 * original para que el caller pueda reportarlo con perror/strerror.
 */
static int shm_map(const char *name, size_t size, int open_flags, mode_t mode, int prot,
                   void **out) {
    int create = (open_flags & O_CREAT) != 0;
    int fd = shm_open(name, open_flags, mode);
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

    void *addr = mmap(NULL, size, prot, MAP_SHARED, fd, 0);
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
    if (shm_map(SHM_STATE_NAME, size, O_CREAT | O_EXCL | O_RDWR, SHM_STATE_MODE,
                PROT_READ | PROT_WRITE, &addr) == -1) {
        return -1;
    }
    memset(addr, 0, size);
    *state = (GameState *)addr;
    return 0;
}

int shm_create_sync(GameSync **sync) {
    void *addr;
    if (shm_map(SHM_SYNC_NAME, sizeof(GameSync), O_CREAT | O_EXCL | O_RDWR, SHM_SYNC_MODE,
                PROT_READ | PROT_WRITE, &addr) == -1) {
        return -1;
    }
    *sync = (GameSync *)addr;
    return 0;
}

int shm_attach_state(unsigned short width, unsigned short height, GameState **state) {
    size_t size = game_state_size(width, height);
    void *addr;
    /* Solo lectura: el estado lo escribe unicamente el master. */
    if (shm_map(SHM_STATE_NAME, size, O_RDONLY, 0, PROT_READ, &addr) == -1) {
        return -1;
    }
    *state = (GameState *)addr;
    return 0;
}

int shm_attach_sync(GameSync **sync) {
    void *addr;
    if (shm_map(SHM_SYNC_NAME, sizeof(GameSync), O_RDWR, 0, PROT_READ | PROT_WRITE, &addr) == -1) {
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
