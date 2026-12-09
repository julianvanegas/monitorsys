/*
 * % de CPU a partir de dos muestras consecutivas:
 *   (Δ tiempo de CPU del proceso / Δ tiempo real) * 100, 100 = un núcleo completo.
 * Un proceso visto por primera vez después del ciclo inicial se mide desde su inicio.
 */
#ifndef MS_CORE_CPU_SAMPLER_H
#define MS_CORE_CPU_SAMPLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/contract/proc_list.h"
#include "core/contract/types.h"

typedef struct {
    const ms_proc_sample *sample; /* apunta a la lista pasada a update */
    double cpu_pct;
    bool cpu_valid;           /* false hasta que existan dos mediciones */
    uint64_t window_start_ns; /* inicio del intervalo que cubre cpu_pct */
} ms_proc_stat;

typedef struct ms_cpu_sampler ms_cpu_sampler;

ms_cpu_sampler *ms_cpu_sampler_create(void);
void ms_cpu_sampler_destroy(ms_cpu_sampler *sampler);

/*
 * Mide cada proceso de `list` en el instante `now_ns` y recuerda la muestra
 * para la siguiente llamada. Devuelve un arreglo de list->count estadísticas
 * propiedad del muestreador (válido hasta la siguiente llamada), o NULL si
 * falta memoria.
 */
const ms_proc_stat *ms_cpu_sampler_update(ms_cpu_sampler *sampler, const ms_proc_list *list,
                                          uint64_t now_ns);

#endif
