#ifndef COLORS_H
#define COLORS_H

#include "chompchamps.h"

#include <ncurses.h>

/*
 * Elementos de la interfaz que no pertenecen a un jugador. Cada uno tiene
 * un color propio para que el rol se lea por color y no solo por posicion
 * (un borde no compite con un titulo, una alerta salta a la vista).
 */
typedef enum {
    UI_BORDER,
    UI_TITLE,
    UI_HEADING,
    UI_REWARD,
    UI_ALERT,
    UI_HINT,
    UI_WINNER,
    UI_ELEMENT_COUNT
} UiElement;

/*
 * Registra en ncurses los pares de color que usa la vista. Debe llamarse
 * una sola vez, despues de initscr() y antes de cualquier dibujo.
 *
 * No falla: si la terminal no soporta color, las funciones de abajo
 * devuelven atributos monocromos equivalentes (negrita, video inverso) y
 * la vista sigue siendo legible.
 */
void colors_init(void);

/* Atributos con los que se dibuja un elemento de la interfaz. */
attr_t ui_attr(UiElement element);

/*
 * Atributos de una celda ya capturada por el jugador `id`: el color del
 * jugador de fondo, en su tono apagado. El id debe ser menor a MAX_PLAYERS.
 */
attr_t player_trail_attr(unsigned char id);

/*
 * Atributos de la celda donde esta parado el jugador `id`: el mismo color
 * que su rastro pero en el tono intenso, para que la cabeza se despegue
 * del cuerpo. El id debe ser menor a MAX_PLAYERS.
 *
 * Solo trae el color: el llamador le suma A_BOLD aparte con wattron, ya que
 * ese realce es siempre el mismo con o sin color disponible.
 */
attr_t player_head_attr(unsigned char id);

/*
 * Atributos para escribir texto del jugador `id` (su fila del marcador):
 * su color como color de letra. El id debe ser menor a MAX_PLAYERS.
 *
 * Igual que player_head_attr, no trae A_BOLD: el llamador lo agrega aparte.
 */
attr_t player_label_attr(unsigned char id);

#endif
