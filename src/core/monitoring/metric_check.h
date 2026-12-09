/*
 * Evalúa una métrica de un proceso frente a los umbrales globales: convierte
 * proceso y umbral en la entrada de la máquina de estados, la avanza, actualiza
 * el estado para la interfaz y añade una alerta cuando se dispara.
 */
#ifndef MS_CORE_METRIC_CHECK_H
#define MS_CORE_METRIC_CHECK_H

#include <stdbool.h>
#include <stdint.h>

#include "core/config/config.h"
#include "core/monitoring/alert.h"
#include "core/monitoring/cpu_sampler.h"
#include "core/monitoring/evaluator.h"
#include "core/monitoring/metric_eval.h"

typedef struct {
    const ms_config *cfg;
    uint64_t now_ns;
    ms_alert_list *alerts;
} ms_check_ctx;

/* Devuelve false solo si no se pudo guardar una alerta (falta de memoria). */
bool ms_metric_check(const ms_check_ctx *ctx, const ms_proc_stat *stat, ms_metric metric,
                     ms_metric_state *state, ms_eval_status *status);

#endif
