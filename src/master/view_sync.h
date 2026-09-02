#ifndef VIEW_SYNC_H
#define VIEW_SYNC_H

#include "chompchamps.h"
#include "children/view.h"

#include <stdbool.h>
#include <sys/types.h>

/*
 * Todo lo que hace falta para notificar a la vista, agrupado porque los tres
 * datos viajan siempre juntos por las funciones del loop principal.
 *
 * `gone` arranca en false y se vuelve true en cuanto se detecta que la vista
 * termino (no arranco nunca, o se murio a mitad de partida). A partir de ahi
 * view_notify no vuelve a intentar hablarle: sin ese latch el master se
 * quedaria esperando un view_done que no va a llegar.
 */
typedef struct {
    pid_t pid; /* NO_VIEW_PID si se corrio sin -v */
    unsigned int delay_ms;
    bool gone;
} ViewNotifier;

void view_notifier_init(ViewNotifier *view, pid_t view_pid, unsigned int delay_ms);

/*
 * Notifica a la vista que hay estado nuevo y espera a que termine de
 * imprimirlo, mas el delay configurado con -d.
 *
 * No hace nada si no hay vista configurada o si ya se detecto que termino.
 * Si la vista muere mientras se la espera, lo detecta y deja `view->gone` en
 * true en vez de bloquearse para siempre; eso no es un error, el llamador
 * decide que hacer (hoy: terminar la partida de forma ordenada).
 *
 * Devuelve 0 en exito, -1 y errno si alguna operacion subyacente falla.
 */
int view_notify(GameSync *sync, ViewNotifier *view);

#endif
