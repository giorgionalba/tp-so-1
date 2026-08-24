#ifndef SCREEN_H
#define SCREEN_H

#include "chompchamps.h"

/*
 * Arranca ncurses y crea los paneles con los que se dibuja la partida. El
 * tamaño del tablero define el layout, asi que hace falta el estado ya
 * mapeado.
 *
 * Si stdout no es una terminal (salida redirigida a un archivo o un pipe)
 * no arranca ncurses: no hay pantalla que dibujar, pero la vista sigue
 * respetando el protocolo con el master, que es lo unico que importa en ese
 * caso.
 *
 * Devuelve 0 en exito, -1 y errno si ncurses no pudo inicializarse.
 */
int screen_open(const GameState *state);

/* Redibuja la pantalla completa con el estado actual del juego. */
void screen_draw(const GameState *state);

/*
 * Espera a que el usuario apriete una tecla, para que el ultimo frame
 * quede a la vista en vez de desaparecer al cerrar ncurses. Vuelve enseguida
 * si no hay nadie que pueda apretarla (stdin no es una terminal), asi la
 * vista no cuelga a un master ejecutado desde un script.
 */
void screen_wait_for_key(void);

/* Cierra ncurses y devuelve la terminal a su estado normal. */
void screen_close(void);

#endif
