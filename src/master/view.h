#ifndef VIEW_H
#define VIEW_H

#include <sys/types.h>

/*
 * Valor que el master usa como pid de la vista cuando no hay vista
 * configurada (no se paso -v, ver config.h): ningun proceso real puede
 * tener este pid, asi que sirve de centinela para saltear todo lo que
 * dependa de ella (por ejemplo, esperarla al finalizar, ver finish.h).
 */
#define NO_VIEW_PID (-1)

/*
 * Crea el proceso de la vista mediante fork + exec de view_path con argv
 * <ancho> <alto> (ver formato esperado en src/view/main.c).
 *
 * En el hijo, hace execv(view_path, argv); si execv falla, imprime el
 * error por stderr y termina el proceso con _exit (no exit, para no
 * re-flushear los buffers de stdio heredados del padre). El hijo nunca
 * retorna de esta funcion salvo por ese error.
 *
 * En el padre, guarda el pid resultante en *view_pid: el master lo
 * necesita mas adelante para esperarlo (waitpid) o señalizarlo en el
 * cleanup final.
 *
 * El llamador es responsable de invocar esta funcion solo cuando hay
 * vista configurada (config.view_path != NULL, ver config.h); no maneja
 * el caso "sin vista" por si misma.
 *
 * Devuelve 0 en exito, -1 y errno si fork() falla.
 */
int view_spawn(const char *view_path, unsigned short width, unsigned short height, pid_t *view_pid);

#endif
