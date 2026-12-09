/*
 * Máquina de estados de una métrica de un proceso:
 *  - sostenido: el valor debe superar el límite durante sustain_ns seguidos;
 *  - cooldown:  no se repite la alerta antes de cooldown_ns desde la anterior;
 *  - histéresis: tras una alerta, solo se rearma cuando el valor baja de
 *                limit * (1 - hysteresis_pct / 100);
 *  - one_shot:  nunca se rearma (el tiempo de CPU acumulado solo crece).
 */
#ifndef MS_CORE_METRIC_EVAL_H
#define MS_CORE_METRIC_EVAL_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool armed;
    bool exceeding;
    uint64_t exceed_since_ns;
    bool alerted_once;
    uint64_t last_alert_ns;
} ms_metric_state;

typedef struct {
    double value;
    double limit;
    uint64_t sustain_ns;
    uint64_t window_start_ns; /* cuándo empezó el intervalo medido */
    uint64_t now_ns;
    uint64_t cooldown_ns;
    double hysteresis_pct;
    bool one_shot;
} ms_metric_input;

void ms_metric_state_init(ms_metric_state *state);

/* Avanza el estado con una medición nueva. Devuelve true si se dispara una alerta. */
bool ms_metric_step(ms_metric_state *state, const ms_metric_input *in);

#endif
