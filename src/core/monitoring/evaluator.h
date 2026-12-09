/*
 * Evaluador de umbrales. Mantiene una máquina de estados por (proceso, métrica),
 * con clave (PID, hora de inicio), y emite alertas. También informa, por
 * proceso, qué métricas exceden ahora mismo y cuáles tienen una alerta activa,
 * para que la TUI las resalte con exactamente la misma lógica que el daemon.
 */
#ifndef MS_CORE_EVALUATOR_H
#define MS_CORE_EVALUATOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/config/config.h"
#include "core/monitoring/alert.h"
#include "core/monitoring/cpu_sampler.h"

#define MS_METRIC_MASK(metric) ((uint8_t)(1u << (metric)))

typedef struct {
    uint8_t exceeding; /* bits MS_METRIC_MASK: valor por encima de su límite ahora */
    uint8_t alerting;  /* por encima del límite y ya alertado (sin rearmar) */
} ms_eval_status;

typedef struct ms_evaluator ms_evaluator;

ms_evaluator *ms_evaluator_create(void);
void ms_evaluator_destroy(ms_evaluator *evaluator);

/* Evalúa un ciclo. Las alertas nuevas se añaden a `alerts` (el host y la hora
 * los completa quien llama). Devuelve false si falta memoria. */
bool ms_evaluator_run(ms_evaluator *evaluator, const ms_config *cfg, const ms_proc_stat *stats,
                      size_t count, uint64_t now_ns, ms_alert_list *alerts);

/* Estado de cada proceso de la última ejecución, paralelo a su arreglo `stats`. */
const ms_eval_status *ms_evaluator_status(const ms_evaluator *evaluator, size_t *count);

#endif
