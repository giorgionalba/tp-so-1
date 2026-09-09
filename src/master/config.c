// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "config.h"

#include "args.h"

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

static int parse_ushort_min(const char *opt, const char *str, unsigned short min,
                             unsigned short *out) {
    unsigned short value;
    if (parse_ushort(str, &value) == -1) {
        fprintf(stderr, "Valor invalido para %s: '%s'\n", opt, str);
        return -1;
    }
    if (value < min) {
        fprintf(stderr, "%s debe ser al menos %u (recibido %u)\n", opt, min, value);
        return -1;
    }
    *out = value;
    return 0;
}

static int parse_uint_opt(const char *opt, const char *str, unsigned int *out) {
    if (parse_uint(str, out) == -1) {
        fprintf(stderr, "Valor invalido para %s: '%s'\n", opt, str);
        return -1;
    }
    return 0;
}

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

static int parse_option_value(const char *opt, const char *value, MasterConfig *config) {
    if (strlen(opt) != 2) {
        fprintf(stderr, "Opcion desconocida: %s\n", opt);
        return -1;
    }

    switch (opt[1]) {
        case 'w':
            return parse_ushort_min(opt, value, DEFAULT_WIDTH, &config->width);
        case 'h':
            return parse_ushort_min(opt, value, DEFAULT_HEIGHT, &config->height);
        case 'd':
            return parse_uint_opt(opt, value, &config->delay_ms);
        case 't':
            return parse_uint_opt(opt, value, &config->timeout_sec);
        case 's':
            return parse_uint_opt(opt, value, &config->seed);
        case 'v':
            config->view_path = value;
            return 0;
        default:
            fprintf(stderr, "Opcion desconocida: %s\n", opt);
            return -1;
    }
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
        if (parse_option_value(opt, value, config) == -1) {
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
