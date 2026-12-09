/* Utilidades de cadenas con límites e independientes del locale, para entrada no confiable. */
#ifndef MS_CORE_STR_H
#define MS_CORE_STR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Copia src en dst (siempre termina en NUL si size > 0). Devuelve strlen(src). */
size_t ms_strlcpy(char *dst, const char *src, size_t size);

/* Copia exactamente `len` bytes de src (truncando si no caben) y termina en NUL. */
void ms_strlcpy_n(char *dst, size_t size, const char *src, size_t len);

bool ms_is_space(char c);

/* Ajusta [*begin, *end) para quitar los espacios iniciales y finales. */
void ms_trim_span(const char **begin, const char **end);

/* Entero decimal sin signo, solo dígitos, con control de desbordamiento. */
bool ms_parse_u64(const char *text, uint64_t *out);

/* Igual que ms_parse_u64 para un tramo de `len` bytes (sin NUL final). */
bool ms_parse_u64_n(const char *text, size_t len, uint64_t *out);

/* Número decimal no negativo "123" o "12.5", independiente del locale. */
bool ms_parse_decimal(const char *text, double *out);

/*
 * Recorre una lista separada por comas. *cursor empieza en la lista y pasa a
 * NULL tras el último elemento. Cada elemento llega sin espacios en los extremos
 * y puede estar vacío.
 */
bool ms_split_next(const char **cursor, const char **item, size_t *len);

#endif
