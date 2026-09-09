// This is a personal academic project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++ and C#: http://www.viva64.com
#include "args.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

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
