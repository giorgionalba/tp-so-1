#include "colors.h"

/*
 * Cantidad de colores a partir de la cual se usa la paleta extendida. Con
 * los 8 colores basicos no alcanza para 9 jugadores distintos, asi que se
 * prefiere la de 256 siempre que la terminal la soporte.
 */
#define EXTENDED_PALETTE_COLORS 256

/*
 * Un color de rastro y uno de cabeza por jugador. El de rastro es un tono
 * apagado (territorio ya capturado) y el de cabeza el mismo tono pero
 * intenso (posicion actual), de modo que la cabeza se distinga sin cambiar
 * el color con el que se identifica al jugador.
 */
typedef struct {
    short trail;
    short head;
} PlayerColors;

/*
 * Los 9 tonos intensos son colores distintos entre si y no variantes de
 * uno mismo. Se evitan negro y blanco a proposito: se confunden con el
 * fondo o con el texto segun el tema de la terminal.
 */
static const PlayerColors PALETTE_EXTENDED[MAX_PLAYERS] = {
    {124, 203}, /* rojo */
    {28, 83},   /* verde */
    {136, 227}, /* amarillo */
    {25, 75},   /* azul */
    {91, 177},  /* violeta */
    {31, 51},   /* turquesa */
    {130, 214}, /* naranja */
    {127, 200}, /* rosa */
    {106, 154}, /* lima */
};

/*
 * Respaldo para terminales de 8 colores. Ahi no hay 9 tonos disponibles y
 * los colores se repiten a partir del septimo jugador: lo que sigue
 * distinguiendolos es el numero que la vista dibuja sobre la cabeza.
 */
static const PlayerColors PALETTE_BASIC[MAX_PLAYERS] = {
    {COLOR_RED, COLOR_RED},         {COLOR_GREEN, COLOR_GREEN},
    {COLOR_YELLOW, COLOR_YELLOW},   {COLOR_BLUE, COLOR_BLUE},
    {COLOR_MAGENTA, COLOR_MAGENTA}, {COLOR_CYAN, COLOR_CYAN},
    {COLOR_RED, COLOR_RED},         {COLOR_GREEN, COLOR_GREEN},
    {COLOR_YELLOW, COLOR_YELLOW},
};

/*
 * Estilo de un elemento de la interfaz: su color en cada paleta y los
 * atributos que no dependen del color, que son los unicos que sobreviven
 * en una terminal monocroma.
 */
typedef struct {
    short extended;
    short basic;
    attr_t attrs;
} UiStyle;

static const UiStyle UI_STYLES[UI_ELEMENT_COUNT] = {
    [UI_BORDER] = {240, COLOR_WHITE, A_DIM},      /* gris oscuro */
    [UI_TITLE] = {51, COLOR_CYAN, A_BOLD},        /* cyan brillante */
    [UI_HEADING] = {250, COLOR_WHITE, A_BOLD},    /* gris claro */
    [UI_REWARD] = {244, COLOR_WHITE, A_DIM},      /* gris medio */
    [UI_ALERT] = {196, COLOR_RED, A_BOLD},        /* rojo */
    [UI_HINT] = {244, COLOR_WHITE, A_DIM},        /* gris medio */
    [UI_WINNER] = {226, COLOR_YELLOW, A_BOLD},    /* amarillo */
};

/*
 * Numero del primer par de color de cada familia. Los pares de ncurses son
 * un unico espacio de indices global, asi que cada familia arranca donde
 * termina la anterior. El 0 no se usa: ncurses lo reserva para el color
 * por defecto de la terminal.
 */
#define PAIR_TRAIL_BASE 1
#define PAIR_HEAD_BASE (PAIR_TRAIL_BASE + MAX_PLAYERS)
#define PAIR_LABEL_BASE (PAIR_HEAD_BASE + MAX_PLAYERS)
#define PAIR_UI_BASE (PAIR_LABEL_BASE + MAX_PLAYERS)

/*
 * Unico estado que sobrevive a colors_init: es lo que consultan los getters
 * para decidir entre un par de color y su equivalente monocromo. La paleta y
 * el fondo elegidos no hacen falta despues, porque de ahi en mas todo se
 * referencia por numero de par.
 */
static bool colors_available = false;

/*
 * Registra los pares de cada jugador con la paleta que corresponda a la
 * terminal. `background` es el fondo de los pares que solo pintan letra.
 */
static void register_player_pairs(const PlayerColors *palette, short background) {
    for (short id = 0; id < MAX_PLAYERS; id++) {
        /* El rastro y la cabeza pintan el fondo de la celda: es lo que hace
         * que dos celdas contiguas queden pegadas y un recorrido se lea como
         * un trazo continuo, sin huecos ni siquiera en diagonal. La letra va
         * en negro porque encima solo se escribe el numero del jugador. */
        init_pair(PAIR_TRAIL_BASE + id, COLOR_BLACK, palette[id].trail);
        init_pair(PAIR_HEAD_BASE + id, COLOR_BLACK, palette[id].head);

        /* Sobre texto se usa el tono intenso: el apagado queda demasiado
         * oscuro para leerse comodo. Es el mismo color, asi que la fila del
         * marcador se sigue asociando con el trazo del tablero. */
        init_pair(PAIR_LABEL_BASE + id, palette[id].head, background);
    }
}

static void register_ui_pairs(bool extended, short background) {
    for (short element = 0; element < UI_ELEMENT_COUNT; element++) {
        short color = extended ? UI_STYLES[element].extended : UI_STYLES[element].basic;
        init_pair(PAIR_UI_BASE + element, color, background);
    }
}

void colors_init(void) {
    colors_available = has_colors();
    if (!colors_available) {
        return;
    }

    start_color();

    /* Con use_default_colors() el -1 pasa a significar "el color que ya tenia
     * la terminal", para no imponer un fondo negro sobre un tema claro. Si no
     * esta soportado se cae a negro, que es el fondo por defecto. */
    short background = use_default_colors() == OK ? -1 : COLOR_BLACK;

    bool extended = COLORS >= EXTENDED_PALETTE_COLORS;

    register_player_pairs(extended ? PALETTE_EXTENDED : PALETTE_BASIC, background);
    register_ui_pairs(extended, background);
}

attr_t ui_attr(UiElement element) {
    attr_t attrs = UI_STYLES[element].attrs;
    return colors_available ? attrs | (attr_t)COLOR_PAIR(PAIR_UI_BASE + element) : attrs;
}

attr_t player_trail_attr(unsigned char id) {
    /* Sin color, el video inverso es lo unico que llena la celda entera y
     * mantiene el trazo continuo. */
    return colors_available ? (attr_t)COLOR_PAIR(PAIR_TRAIL_BASE + id) : A_REVERSE;
}

attr_t player_head_attr(unsigned char id) {
    return colors_available ? (attr_t)COLOR_PAIR(PAIR_HEAD_BASE + id) : A_REVERSE;
}

attr_t player_label_attr(unsigned char id) {
    return colors_available ? (attr_t)COLOR_PAIR(PAIR_LABEL_BASE + id) : A_NORMAL;
}
