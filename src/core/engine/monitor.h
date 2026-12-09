/*
 * Motor de vigilancia: un ciclo = recolectar -> medir CPU -> evaluar ->
 * sellar alertas -> notificar. Solo usa el contrato de plataforma, así que el
 * daemon (con canales) y la TUI (sin ellos) lo comparten sin cambios.
 */
#ifndef MS_CORE_MONITOR_H
#define MS_CORE_MONITOR_H

#include <stdbool.h>
#include <stddef.h>

#include "core/alerting/notifier.h"
#include "core/base/error.h"
#include "core/config/config.h"
#include "core/monitoring/cpu_sampler.h"
#include "core/monitoring/evaluator.h"

typedef struct ms_monitor ms_monitor;

/* Con notifier NULL evalúa sin notificar (lo usa la TUI). */
ms_monitor *ms_monitor_create(ms_notifier *notifier);
void ms_monitor_destroy(ms_monitor *monitor);

bool ms_monitor_tick(ms_monitor *monitor, const ms_config *cfg, ms_error *err);

/* Resultados del último ciclo, válidos hasta el siguiente. Devuelve la cantidad. */
size_t ms_monitor_processes(const ms_monitor *monitor, const ms_proc_stat **stats,
                            const ms_eval_status **status);
const ms_sys_totals *ms_monitor_system(const ms_monitor *monitor);

#endif
