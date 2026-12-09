/*
 * Analizadores puros del texto de /proc. Reciben un búfer y nunca tocan el
 * sistema de archivos, así que cualquier entrada malformada u hostil se puede
 * probar directamente con tests unitarios.
 */
#ifndef MS_LINUX_PROC_PARSE_H
#define MS_LINUX_PROC_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/contract/types.h"

typedef struct {
    char comm[MS_NAME_MAX];
    uint64_t utime_ticks;
    uint64_t stime_ticks;
    uint64_t start_ticks; /* desde el arranque */
    uint64_t rss_pages;
} ms_linux_stat;

/*
 * Analiza /proc/<pid>/stat. El nombre (campo 2) puede contener espacios y
 * paréntesis, p. ej. "a) b (c", así que va del primer '(' al ÚLTIMO ')'.
 */
bool ms_linux_parse_stat(const char *buf, size_t len, ms_linux_stat *out);

/* Une con espacios el /proc/<pid>/cmdline separado por NUL y extrae el nombre
 * base de argv[0]. Ambas salidas son "" para los hilos del kernel. */
void ms_linux_parse_cmdline(const char *buf, size_t len, char *cmdline, size_t cmdline_size,
                            char *exe, size_t exe_size);

/* MemTotal y MemAvailable (MemFree en kernels que no lo tienen), en bytes. */
bool ms_linux_parse_meminfo(const char *buf, uint64_t *total, uint64_t *available);

/* Las tres cargas medias de /proc/loadavg. */
bool ms_linux_parse_loadavg(const char *buf, double load[3]);

/* Ticks de reloj a nanosegundos sin desbordamiento intermedio. */
uint64_t ms_linux_ticks_to_ns(uint64_t ticks, uint64_t hz);

#endif
