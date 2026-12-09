/*
 * Tipos de datos normalizados que comparten el core y todos los módulos de
 * plataforma. Las unidades son fijas: tiempo en nanosegundos, memoria en bytes,
 * usuarios por nombre. El core nunca ve ticks, páginas ni uids.
 */
#ifndef MS_CORE_TYPES_H
#define MS_CORE_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MS_NS_PER_SEC 1000000000ULL
#define MS_BYTES_PER_MB (1024ULL * 1024ULL)

#define MS_USER_MAX 33
#define MS_NAME_MAX 64
#define MS_CMDLINE_MAX 512
#define MS_HOST_MAX 256

/* Un proceso se identifica por su PID más su hora de inicio, para que un PID
 * reutilizado nunca se confunda con el proceso que lo tuvo antes. */
typedef struct {
    int32_t pid;
    uint64_t start_ns; /* mismo origen que ms_clock.monotonic_ns */
} ms_proc_key;

typedef struct {
    ms_proc_key key;
    char user[MS_USER_MAX];
    char name[MS_NAME_MAX];     /* nombre corto del proceso (el SO puede truncarlo) */
    char exe_name[MS_NAME_MAX]; /* nombre base del ejecutable / argv[0]; puede estar vacío */
    char cmdline[MS_CMDLINE_MAX];
    uint64_t cpu_time_ns; /* tiempo de CPU acumulado de usuario + sistema */
    uint64_t rss_bytes;   /* memoria residente (RSS) */
} ms_proc_sample;

typedef struct {
    uint32_t cpu_count;
    uint64_t mem_total_bytes;
    uint64_t mem_free_bytes;
    double load_avg[3];
} ms_sys_totals;

static inline bool ms_proc_key_equal(ms_proc_key a, ms_proc_key b) {
    return a.pid == b.pid && a.start_ns == b.start_ns;
}

#endif
