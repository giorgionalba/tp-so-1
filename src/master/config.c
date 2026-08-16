#include "config.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MIN_PLAYERS 1

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Uso: %s [-w width] [-h height] [-d delay] [-t timeout] [-s seed] "
            "[-v view] -p player1 [player2 ...]\n"
            "  -w width    ancho del tablero (default y minimo: %d)\n"
            "  -h height   alto del tablero (default y minimo: %d)\n"
            "  -d delay    ms de espera del master al imprimir el estado (default: %d)\n"
            "  -t timeout  segundos sin movimientos validos antes de terminar (default: %d)\n"
            "  -s seed     semilla para la generacion del tablero (default: time(NULL))\n"
            "  -v view     ruta del binario de la vista (default: sin vista)\n"
            "  -p players  rutas de los binarios de los jugadores (minimo 1, maximo %d)\n",
            prog, DEFAULT_WIDTH, DEFAULT_HEIGHT, DEFAULT_DELAY_MS, DEFAULT_TIMEOUT_SEC,
            MAX_PLAYERS);
}

/* Parsea un entero sin signo en base 10, sin espacios ni signo. */
static int parse_uint(const char *str, unsigned long *out) {
    if (str == NULL || *str == '\0') {
        return -1;
    }

    char *endptr;
    errno = 0;
    unsigned long value = strtoul(str, &endptr, 10);
    if (errno != 0 || *endptr != '\0') {
        return -1;
    }

    *out = value;
    return 0;
}

/*
 * Parsea un valor unsigned short (usado para -w y -h), validando que no
 * supere USHRT_MAX y que respete el minimo indicado.
 */
static int parse_ushort_min(const char *opt, const char *str, unsigned short min,
                             unsigned short *out) {
    unsigned long value;
    if (parse_uint(str, &value) == -1 || value > USHRT_MAX) {
        fprintf(stderr, "Valor invalido para %s: '%s'\n", opt, str);
        return -1;
    }
    if (value < min) {
        fprintf(stderr, "%s debe ser al menos %u (recibido %lu)\n", opt, min, value);
        return -1;
    }
    *out = (unsigned short)value;
    return 0;
}

static int parse_uint_opt(const char *opt, const char *str, unsigned int *out) {
    unsigned long value;
    if (parse_uint(str, &value) == -1 || value > UINT_MAX) {
        fprintf(stderr, "Valor invalido para %s: '%s'\n", opt, str);
        return -1;
    }
    *out = (unsigned int)value;
    return 0;
}

/*
 * Consume argv[i..] como rutas de jugadores mientras no empiecen con '-',
 * hasta encontrar otra opcion, el final de argv, o alcanzar MAX_PLAYERS.
 * Devuelve el indice del primer argumento no consumido, o -1 en error.
 */
static int parse_players(int argc, char *argv[], int i, MasterConfig *config) {
    config->player_count = 0;
    while (i < argc && argv[i][0] != '-') {
        if (config->player_count >= MAX_PLAYERS) {
            fprintf(stderr, "Cantidad de jugadores invalida: maximo %d\n", MAX_PLAYERS);
            return -1;
        }
        config->player_paths[config->player_count++] = argv[i];
        i++;
    }

    if (config->player_count < MIN_PLAYERS) {
        fprintf(stderr, "-p requiere al menos %d jugador/es\n", MIN_PLAYERS);
        return -1;
    }

    return i;
}

int parse_master_args(int argc, char *argv[], MasterConfig *config) {
    config->width = DEFAULT_WIDTH;
    config->height = DEFAULT_HEIGHT;
    config->delay_ms = DEFAULT_DELAY_MS;
    config->timeout_sec = DEFAULT_TIMEOUT_SEC;
    config->seed = (unsigned int)time(NULL);
    config->view_path = NULL;
    config->player_count = 0;

    int seen_p = 0;

    int i = 1;
    while (i < argc) {
        const char *opt = argv[i];

        if (strcmp(opt, "-p") == 0) {
            i = parse_players(argc, argv, i + 1, config);
            if (i == -1) {
                print_usage(argv[0]);
                return -1;
            }
            seen_p = 1;
            continue;
        }

        /* El resto de las opciones toman exactamente un valor. */
        if (i + 1 >= argc) {
            fprintf(stderr, "Falta valor para %s\n", opt);
            print_usage(argv[0]);
            return -1;
        }
        const char *value = argv[i + 1];

        int ok;
        if (strcmp(opt, "-w") == 0) {
            ok = parse_ushort_min(opt, value, DEFAULT_WIDTH, &config->width);
        } else if (strcmp(opt, "-h") == 0) {
            ok = parse_ushort_min(opt, value, DEFAULT_HEIGHT, &config->height);
        } else if (strcmp(opt, "-d") == 0) {
            ok = parse_uint_opt(opt, value, &config->delay_ms);
        } else if (strcmp(opt, "-t") == 0) {
            ok = parse_uint_opt(opt, value, &config->timeout_sec);
        } else if (strcmp(opt, "-s") == 0) {
            ok = parse_uint_opt(opt, value, &config->seed);
        } else if (strcmp(opt, "-v") == 0) {
            config->view_path = value;
            ok = 0;
        } else {
            fprintf(stderr, "Opcion desconocida: %s\n", opt);
            ok = -1;
        }

        if (ok == -1) {
            print_usage(argv[0]);
            return -1;
        }
        i += 2;
    }

    if (!seen_p) {
        fprintf(stderr, "Falta la opcion obligatoria -p\n");
        print_usage(argv[0]);
        return -1;
    }

    return 0;
}
