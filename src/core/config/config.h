/* Modelo en memoria de monitorsys.conf. Los umbrales son globales: valen para
 * todos los procesos (no hay reglas por usuario ni por programa). */
#ifndef MS_CORE_CONFIG_H
#define MS_CORE_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/contract/types.h"

typedef enum {
    MS_LIMIT_CPU_PCT,     /* % de CPU sostenido, 100 = un núcleo */
    MS_LIMIT_CPU_SUSTAIN, /* cuánto tiempo debe mantenerse la CPU por encima, ns */
    MS_LIMIT_MEM,         /* memoria residente, bytes */
    MS_LIMIT_CPUTIME,     /* tiempo de CPU acumulado, ns */
    MS_LIMIT_COUNT
} ms_limit_field;

#define MS_LIMIT_BIT(field) (1u << (field))

/* Conjunto de umbrales donde cada campo puede no estar definido (bit ausente en `set`). */
typedef struct {
    uint32_t set;
    double cpu_pct;
    uint64_t cpu_sustain_ns;
    uint64_t mem_bytes;
    uint64_t cputime_ns;
} ms_limits;

typedef struct {
    char (*items)[MS_NAME_MAX];
    size_t count;
    size_t cap;
} ms_name_list;

enum { MS_CHANNEL_SYSLOG = 1u << 0, MS_CHANNEL_EMAIL = 1u << 1 };

typedef struct {
    uint32_t interval_sec;
    uint32_t cooldown_sec;
    double hysteresis_pct;
    uint32_t channels; /* bits MS_CHANNEL_*; syslog siempre activo */
    ms_name_list exclude;
    ms_limits limits; /* umbrales: valen para todos los procesos */
} ms_config;

/* Inicializa con los valores por defecto documentados (2 s, 600 s, 10 %, syslog). */
void ms_config_init(ms_config *cfg);
void ms_config_free(ms_config *cfg);

bool ms_name_list_add(ms_name_list *list, const char *name, size_t len);
bool ms_name_list_contains(const ms_name_list *list, const char *name);

#endif
