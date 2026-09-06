#ifndef CHILD_EXEC_H
#define CHILD_EXEC_H

/*
 * Reemplaza al proceso actual por `path`, pasandole el tablero por argv:
 *
 *     <path> <width> <height> [extra_arg]
 *
 * `extra_arg` es el id para un jugador y NULL para la vista, que no lo recibe.
 *
 * No retorna: se llama siempre desde un hijo ya forkeado, donde lo unico
 * sensato ante un execv fallido es reportar y salir con EXIT_FAILURE (_exit,
 * no exit, para no correr los atexit heredados del master).
 */
_Noreturn void child_exec_board_args(const char *path, unsigned short width, unsigned short height,
                                      const char *extra_arg);

#endif
