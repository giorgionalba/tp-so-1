#ifndef SYNC_H
#define SYNC_H

#include "chompchamps.h"

/*
 * Inicializa todos los semaforos de un GameSync ya mapeado, con los
 * valores indicados en el enunciado:
 *   view_notify=0, view_done=0, writer_mutex=1, state_mutex=1,
 *   readers_count_mutex=1, readers_count=0, player_turn[i]=1
 *
 * Debe llamarse una unica vez, desde el master, inmediatamente despues de
 * shm_create_sync() y antes de crear la vista o los jugadores (son ellos
 * quienes se conectan a semaforos ya inicializados, nunca los inicializan).
 *
 * Si falla la inicializacion de algun semaforo, destruye los que ya se
 * habian inicializado antes de devolver el error.
 *
 * Devuelve 0 en exito, -1 y errno en error.
 */
int sync_init(GameSync *sync);

/*
 * Destruye todos los semaforos de un GameSync. Debe llamarse solo desde el
 * master, una vez terminado el juego y despues de que la vista y los
 * jugadores hayan finalizado (nadie debe estar esperando en un semaforo
 * cuando se destruye).
 */
void sync_destroy(GameSync *sync);

/*
 * Lado lector (jugador) del problema de lectores-escritores con
 * prevencion de inanicion del escritor: el master es el unico escritor
 * del GameState, y cualquier cantidad de jugadores puede leerlo en
 * simultaneo. Cada jugador debe invocar state_read_lock() antes de leer
 * el GameState compartido y state_read_unlock() apenas termina de
 * leerlo, para nunca ver un estado a medio escribir por el master sin
 * bloquear a otros jugadores que esten leyendo al mismo tiempo. La vista
 * no participa de este protocolo (se sincroniza aparte via view_notify/
 * view_done).
 *
 * Devuelven 0 en exito, -1 y errno en error. Si falla un paso intermedio,
 * se deshace lo ya adquirido antes de devolver el error. Una interrupcion
 * por señal (EINTR) durante alguna espera interna se reintenta sola, no
 * es un error (ver sem_wait_retry en sync.c) -- relevante porque el
 * master instala handlers de SIGTERM/SIGUSR1 que quedan desbloqueados
 * todo el tiempo (ver signals.h en src/master).
 */
int state_read_lock(GameSync *sync);
int state_read_unlock(GameSync *sync);

/*
 * Lado escritor (master) del mismo problema: el master es el unico
 * escritor del GameState, y debe invocar state_writer_lock() antes de
 * leer y/o modificar el tablero o los jugadores, y state_writer_unlock()
 * apenas termina, para que ningun jugador vea un estado a medio escribir.
 *
 * state_writer_lock() toma primero writer_mutex y lo mantiene tomado
 * durante toda la escritura (a diferencia de un lector, que lo libera
 * apenas se registra en readers_count). Es justamente eso lo que evita
 * que el master quede esperando indefinidamente: en cuanto quiere
 * escribir, ningun jugador nuevo puede empezar a leer hasta que termine
 * (ver state_read_lock en sync.c), asi que la cantidad de lectores que
 * puede tener que esperar esta acotada a los que ya habian entrado antes
 * de que el pidiera el candado, nunca crece sin limite mientras el
 * escritor espera.
 *
 * Devuelven 0 en exito, -1 y errno en error. Si state_writer_lock()
 * falla al tomar state_mutex despues de haber tomado writer_mutex, lo
 * libera antes de devolver el error (para no dejarlo tomado para
 * siempre). state_writer_unlock() intenta liberar ambos aunque el
 * primero falle, para no dejar ninguno tomado de mas.
 */
int state_writer_lock(GameSync *sync);
int state_writer_unlock(GameSync *sync);

#endif
