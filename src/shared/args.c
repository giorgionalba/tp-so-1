#include "args.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

/*
 * Nucleo compartido por parse_ushort y parse_uint: parsea un unsigned long
 * en base 10, sin espacios ni basura al final y sin overflow.
 *
 * strtoul() por si sola acepta un signo '-' inicial e interpreta el numero
 * como wraparound (ver strtoul(3)) en vez de rechazarlo, asi que ese caso se
 * filtra aca de forma explicita.
 */
static int parse_ulong(const char *str, unsigned long *out) {
    if (str == NULL || str[0] == '\0' || str[0] == '-') {
        return -1;
    }

    char *end;
    errno = 0;
    unsigned long value = strtoul(str, &end, 10);
    if (errno != 0 || *end != '\0') {
        return -1;
    }

    *out = value;
    return 0;
}

int parse_ushort(const char *str, unsigned short *out) {
    unsigned long value;
    if (parse_ulong(str, &value) == -1 || value > USHRT_MAX) {
        return -1;
    }
    *out = (unsigned short)value;
    return 0;
}

int parse_uint(const char *str, unsigned int *out) {
    unsigned long value;
    if (parse_ulong(str, &value) == -1 || value > UINT_MAX) {
        return -1;
    }
    *out = (unsigned int)value;
    return 0;
}
