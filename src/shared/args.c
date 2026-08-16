#include "args.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>

int parse_ushort(const char *str, unsigned short *out) {
    char *end;
    errno = 0;
    long value = strtol(str, &end, 10);
    if (errno != 0 || end == str || *end != '\0' || value < 0 || value > USHRT_MAX) {
        return -1;
    }
    *out = (unsigned short)value;
    return 0;
}
