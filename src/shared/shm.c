// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "shm.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define SHM_STATE_MODE 0640
#define SHM_SYNC_MODE 0660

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
    close(fd);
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

void shm_unlink_state(void) {
    shm_unlink(SHM_STATE_NAME);
}

void shm_unlink_sync(void) {
    shm_unlink(SHM_SYNC_NAME);
}
