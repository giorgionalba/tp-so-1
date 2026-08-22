#ifndef SHM_H
#define SHM_H

#include "chompchamps.h"

/*
 * Crea (O_CREAT | O_EXCL) y mapea la memoria compartida del estado del
 * juego, dimensionada segun el ancho y alto del tablero. La memoria queda
 * inicializada en cero (jugadores, tablero, flags, todo en 0/false).
 * Debe ser llamada unicamente por el master, antes de crear la vista y los
 * jugadores.
 *
 * Devuelve 0 y setea *state en exito, -1 y errno en error.
 */
int shm_create_state(unsigned short width, unsigned short height, GameState **state);

/*
 * Crea (O_CREAT | O_EXCL) y mapea la memoria compartida de sincronizacion.
 * El contenido queda sin inicializar: los semaforos deben inicializarse
 * aparte con sync_init() antes de que otro proceso se conecte.
 * Debe ser llamada unicamente por el master.
 *
 * Devuelve 0 y setea *sync en exito, -1 y errno en error.
 */
int shm_create_sync(GameSync **sync);

/*
 * Se conecta a una memoria de estado ya creada por el master. width y
 * height deben coincidir con los que uso el master, ya que determinan el
 * tamano a mapear (los reciben la vista y el jugador como parametros).
 *
 * El mapeo es de SOLO LECTURA: escribir en *state aborta con SIGSEGV. Es lo
 * unico que permite el master de referencia, que crea el estado sin permiso
 * de escritura para sus hijos.
 *
 * Devuelve 0 y setea *state en exito, -1 y errno en error.
 */
int shm_attach_state(unsigned short width, unsigned short height, GameState **state);

/*
 * Se conecta a una memoria de sincronizacion ya creada por el master.
 *
 * Devuelve 0 y setea *sync en exito, -1 y errno en error.
 */
int shm_attach_sync(GameSync **sync);

/* Desmapea el estado (equivalente a munmap). Cualquier proceso, al salir. */
void shm_unmap_state(GameState *state, unsigned short width, unsigned short height);

/* Desmapea la sincronizacion (equivalente a munmap). Cualquier proceso, al salir. */
void shm_unmap_sync(GameSync *sync);

/*
 * Elimina el nombre "/game_state" del sistema (shm_unlink). Debe llamarse
 * solo desde el master, una vez que todos los demas procesos terminaron.
 */
void shm_destroy_state(void);

/*
 * Elimina el nombre "/game_sync" del sistema (shm_unlink). Debe llamarse
 * solo desde el master, una vez que todos los demas procesos terminaron.
 */
void shm_destroy_sync(void);

#endif
