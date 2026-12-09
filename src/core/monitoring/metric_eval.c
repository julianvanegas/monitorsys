#include "core/monitoring/metric_eval.h"

#include <string.h>

void ms_metric_state_init(ms_metric_state *state) {
    memset(state, 0, sizeof *state);
    state->armed = true;
}

static uint64_t elapsed(uint64_t since, uint64_t now) {
    return now > since ? now - since : 0;
}

static void maybe_rearm(ms_metric_state *state, const ms_metric_input *in) {
    double rearm_level = in->limit * (1.0 - in->hysteresis_pct / 100.0);
    if (!state->armed && !in->one_shot && in->value < rearm_level) {
        state->armed = true;
    }
}

static bool in_cooldown(const ms_metric_state *state, const ms_metric_input *in) {
    return state->alerted_once && elapsed(state->last_alert_ns, in->now_ns) < in->cooldown_ns;
}

bool ms_metric_step(ms_metric_state *state, const ms_metric_input *in) {
    maybe_rearm(state, in);
    if (in->value <= in->limit) {
        state->exceeding = false;
        return false;
    }
    if (!state->exceeding) {
        state->exceeding = true;
        state->exceed_since_ns = in->window_start_ns;
    }
    if (!state->armed || elapsed(state->exceed_since_ns, in->now_ns) < in->sustain_ns ||
        in_cooldown(state, in)) {
        return false;
    }
    state->armed = false;
    state->alerted_once = true;
    state->last_alert_ns = in->now_ns;
    return true;
}
