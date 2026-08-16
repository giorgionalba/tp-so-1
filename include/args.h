#ifndef ARGS_H
#define ARGS_H

/*
 * Parsea `str` como un unsigned short en base 10, validando que sea un
 * numero valido (sin basura al final, sin overflow, no negativo).
 *
 * Devuelve 0 y setea *out en exito, -1 en error.
 */
int parse_ushort(const char *str, unsigned short *out);

#endif
