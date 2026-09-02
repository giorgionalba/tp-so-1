#ifndef VIEW_H
#define VIEW_H

#include "pipes.h"

#include <stdbool.h>
#include <sys/types.h>

#define NO_VIEW_PID (-1)

int view_spawn(const char *view_path, unsigned short width, unsigned short height, PlayerPipe pipes[],
                unsigned char player_count, pid_t *view_pid);

/*
 * Deja en *exited si el proceso de la vista ya termino. Solo observa: no lo
 * cosecha, asi que finish_wait_children sigue siendo el unico que hace
 * waitpid y el unico que reporta como termino cada hijo.
 *
 * Sirve para detectar una vista que no llego a arrancar (execv fallido) o que
 * se murio a mitad de partida: en los dos casos nadie va a postear view_done,
 * y esperarla con un sem_wait comun colgaria al master para siempre.
 *
 * Devuelve 0 en exito, -1 y errno si waitid falla.
 */
int view_has_exited(pid_t view_pid, bool *exited);

#endif
