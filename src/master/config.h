#ifndef CONFIG_H
#define CONFIG_H

#include "chompchamps.h"

typedef struct {
    unsigned short width;
    unsigned short height;
    unsigned int delay_ms;
    unsigned int timeout_sec;
    unsigned int seed;
    const char *view_path;                    /* NULL si no se paso -v (sin vista) */
    const char *player_paths[MAX_PLAYERS];
    int player_count;
} MasterConfig;

/*
 * Parsea argv segun las opciones del master: -w, -h, -d, -t, -s, -v y -p,
 * aceptando cualquier orden entre ellas. Los campos no especificados en
 * argv quedan con su valor por defecto (ver DEFAULT_* en chompchamps.h).
 *
 * -p es obligatoria y consume los argumentos siguientes que no empiecen
 * con '-' como rutas de jugadores (entre 1 y MAX_PLAYERS).
 *
 * Devuelve 0 en exito, con config completamente inicializado. Devuelve -1
 * si algun argumento es invalido (opcion desconocida, falta valor, valor
 * fuera de rango, -p ausente o con una cantidad de jugadores invalida),
 * habiendo impreso por stderr un mensaje describiendo el error y el modo
 * de uso.
 */
int parse_master_args(int argc, char *argv[], MasterConfig *config);

#endif
