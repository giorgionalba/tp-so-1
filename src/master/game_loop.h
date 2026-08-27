#ifndef GAME_LOOP_H
#define GAME_LOOP_H

#include "chompchamps.h"
#include "children/pipes.h"

#include <stdbool.h>

/*
 * Loop principal de atencion de jugadores: espera solicitudes de
 * movimiento en los pipes de los jugadores no bloqueados via pselect, y
 * las atiende en politica round-robin -- retomando siempre desde el
 * siguiente al ultimo atendido, nunca reiniciando el barrido desde el
 * jugador 0, para no introducir un sesgo sistematico hacia ninguno.
 *
 * Por cada solicitud recibida:
 *   - la valida y aplica sobre el tablero (board_apply_move) bajo
 *     state_writer_lock/unlock, para que ningun jugador la vea a medio
 *     escribir,
 *   - si resulto valida, recalcula bajo el mismo lock que jugadores se
 *     quedaron sin movidas posibles (board_update_blocked_players): no
 *     hace falta esperar a que cada uno lo note por su cuenta en su
 *     propio turno,
 *   - libera player_turn[id] (player_turn_release), habilitando la
 *     proxima solicitud de ese jugador,
 *   - si has_view es true, notifica el cambio a la vista y espera a que
 *     termine de imprimir (view_sync).
 *
 * Un EOF (o un error real de lectura) en el pipe de un jugador se trata
 * como que ese jugador ya no esta disponible: se marca
 * state->players[id].blocked, se deja constancia del evento por stderr,
 * se cierra su extremo de lectura (pipes[id].read_fd queda en -1) y, si
 * hay vista, se la notifica. Notar que este flag es el mismo que usa la
 * recalculacion de movidas posibles: players[id].blocked puede quedar en
 * true por quedarse sin movidas (proceso todavia vivo) o por EOF
 * (proceso terminado) -- son motivos distintos con el mismo efecto sobre
 * el loop (dejar de esperar solicitudes de ese jugador), pero solo el
 * segundo implica que el proceso ya no existe (ver pipes.h y finish.h,
 * que si necesitan esa distincion). Una interrupcion por señal (EINTR)
 * en ese mismo read() no es ni EOF ni error: el jugador sigue ahi, con
 * su solicitud todavia sin leer, y se lo vuelve a intentar despues (ver
 * service_ready_players en game_loop.c).
 *
 * El loop retorna por cualquiera de estos tres motivos:
 *   - todos los jugadores quedan bloqueados (sin movidas posibles, o con
 *     su pipe cerrado);
 *   - pasaron timeout_sec segundos desde el ultimo movimiento valido
 *     (parametro -t) sin que se procese uno nuevo;
 *   - se recibe SIGTERM (ver signals.h), que se instala y maneja desde
 *     aca adentro.
 * En los tres casos la finalizacion es identica, tal como pide el
 * enunciado: deja state->game_over en true y, si hay vista, le notifica
 * una ultima vez para que imprima el estado final y termine su propio
 * loop.
 *
 * SIGUSR1 (ver signals.h) alterna pausa/reanudacion en vez de terminar el
 * loop: mientras state->paused es true, no se cuenta tiempo de timeout ni
 * se leen/procesan solicitudes de movimiento -- el loop se bloquea sin
 * limite de tiempo esperando la proxima señal en vez de sondear los pipes
 * de los jugadores. Al reanudar, el timeout retoma exactamente donde
 * habia quedado (se descuenta la duracion de la pausa). SIGTERM sigue
 * terminando el juego igual aunque llegue en medio de una pausa. Cada
 * cambio de state->paused se publica bajo state_writer_lock y, si hay
 * vista, se le notifica de inmediato (no espera a un evento de juego que
 * con el procesamiento congelado podria tardar en llegar).
 *
 * SIGTERM y SIGUSR1 se manejan con el mecanismo tradicional de señales
 * (sigaction(2), ver signals.h): quedan desbloqueadas todo el tiempo,
 * salvo en la breve seccion critica que rodea a cada pselect (bloquear,
 * chequear los flags, pselect, desbloquear), que es la unica parte del
 * loop donde su recepcion podria perderse por una condicion de carrera
 * (ver pselect(2) y el comentario de signals_unblock en signals.h para
 * el detalle de por que hace falta desbloquear explicitamente despues,
 * no solo confiar en que pselect restaure la mascara). Como quedan
 * desbloqueadas la mayor parte del tiempo, tambien pueden interrumpir
 * (EINTR) cualquier otra espera bloqueante del master fuera de esa
 * seccion critica (sem_wait en sync.c, read() de un pipe de jugador
 * aca mismo), que deben tolerarlo en vez de tratarlo como error real.
 *
 * Devuelve 0 en exito, -1 y errno si pselect, read, clock_gettime,
 * state_writer_lock/unlock, player_turn_release, view_sync o la
 * instalacion/bloqueo de los handlers de señales fallan.
 */
int game_loop_run(GameState *state, GameSync *sync, PlayerPipe pipes[], unsigned char player_count,
                   unsigned int delay_ms, unsigned int timeout_sec, bool has_view);

#endif
