/* Formatos compactos para las columnas de la TUI. */
#ifndef MS_TUI_FORMAT_H
#define MS_TUI_FORMAT_H

#include <stddef.h>
#include <stdint.h>

/* Bytes en MiB o GiB: "512.0M", "2.00G" (error de redondeo < 0,1 %). */
void ms_fmt_bytes(uint64_t bytes, char *buf, size_t size);

/* Tiempo de CPU: "M:SS.cc" por debajo de una hora y "H:MM:SS" a partir de ahí. */
void ms_fmt_cputime(uint64_t ns, char *buf, size_t size);

/* Métricas en exceso: "CPU! MEM" ('!' = alerta activa). Vacío si ninguna. */
void ms_fmt_exceeding(uint8_t exceeding, uint8_t alerting, char *buf, size_t size);

/*
 * Copia texto no confiable apto para la terminal: los bytes de control pasan a
 * '?' (un nombre de proceso no puede mandar secuencias de escape), y si hay que
 * truncar no se corta un carácter UTF-8 por la mitad.
 */
void ms_tui_sanitize(const char *src, char *dst, size_t size);

/* Bytes de `text` que caben en `max_cols` columnas sin partir caracteres UTF-8
 * (cada carácter ocupa una columna). En *cols devuelve las columnas usadas. */
size_t ms_utf8_fit(const char *text, size_t max_cols, size_t *cols);

#endif
