#ifndef VIEW_SYNC_H
#define VIEW_SYNC_H

#include "chompchamps.h"

/*
 * Protocolo lado-master de sincronizacion con la vista: notifica que hay
 * un cambio de estado por imprimir (sem_post sobre view_notify), espera
 * a que la vista termine de imprimir (sem_wait sobre view_done), y luego
 * duerme `delay_ms` milisegundos (parametro -d) antes de devolver el
 * control.
 *
 * Debe llamarse una unica vez por cada cambio de estado, y unicamente
 * cuando hay vista configurada (config.view_path != NULL, ver
 * config.h): sin vista, nadie va a hacer nunca sem_wait(view_notify), asi
 * que llamarla dejaria al master esperando view_done para siempre.
 *
 * El sleep final se hace con nanosleep (sin espera activa). Si una senal
 * lo interrumpe antes de completarse, se corta la espera ahi mismo en
 * vez de reintentar dormir el resto: prioriza la baja latencia de
 * reaccion a SIGTERM/SIGUSR1 (ver enunciado) por sobre respetar el delay
 * exacto.
 *
 * Devuelve 0 en exito, -1 y errno si sem_post/sem_wait/nanosleep falla
 * (una interrupcion de nanosleep por senal no cuenta como falla).
 */
int view_sync(GameSync *sync, unsigned int delay_ms);

#endif
