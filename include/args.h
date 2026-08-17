#ifndef ARGS_H
#define ARGS_H

/*
 * Parsea `str` como un unsigned short en base 10, validando que sea un
 * numero valido: sin signo, sin basura al final, sin overflow.
 *
 * Devuelve 0 y setea *out en exito, -1 en error.
 */
int parse_ushort(const char *str, unsigned short *out);

/*
 * Igual que parse_ushort pero para unsigned int (usado por opciones que no
 * necesitan acotarse a USHRT_MAX, como delay/timeout/seed del master).
 *
 * Devuelve 0 y setea *out en exito, -1 en error.
 */
int parse_uint(const char *str, unsigned int *out);

#endif
