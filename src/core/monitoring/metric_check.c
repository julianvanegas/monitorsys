#include "core/monitoring/metric_check.h"

#include "core/base/str.h"

typedef struct {
    double limit;
    uint64_t sustain_ns;
} metric_limit;

static bool limit_for(const ms_limits *l, ms_metric metric, metric_limit *out) {
    out->sustain_ns = 0;
    switch (metric) {
    case MS_METRIC_CPU:
        out->limit = l->cpu_pct;
        out->sustain_ns = (l->set & MS_LIMIT_BIT(MS_LIMIT_CPU_SUSTAIN)) ? l->cpu_sustain_ns : 0;
        return (l->set & MS_LIMIT_BIT(MS_LIMIT_CPU_PCT)) != 0;
    case MS_METRIC_MEM:
        out->limit = (double)l->mem_bytes;
        return (l->set & MS_LIMIT_BIT(MS_LIMIT_MEM)) != 0;
    case MS_METRIC_CPUTIME:
        out->limit = (double)l->cputime_ns;
        return (l->set & MS_LIMIT_BIT(MS_LIMIT_CPUTIME)) != 0;
    default:
        return false;
    }
}

/* Valor actual de una métrica y el inicio del intervalo que describe. */
static bool value_for(const ms_proc_stat *stat, ms_metric metric, uint64_t now, double *value,
                      uint64_t *window_start) {
    *window_start = now;
    switch (metric) {
    case MS_METRIC_CPU:
        *value = stat->cpu_pct;
        *window_start = stat->window_start_ns;
        return stat->cpu_valid;
    case MS_METRIC_MEM:
        *value = (double)stat->sample->rss_bytes;
        return true;
    case MS_METRIC_CPUTIME:
        *value = (double)stat->sample->cpu_time_ns;
        return true;
    default:
        return false;
    }
}

static bool push_alert(ms_alert_list *alerts, const ms_proc_sample *proc, ms_metric metric,
                       double value, const metric_limit *lim) {
    ms_alert *alert = ms_alert_list_push(alerts);
    if (alert == NULL) {
        return false;
    }
    alert->pid = proc->key.pid;
    ms_strlcpy(alert->user, proc->user, sizeof alert->user);
    ms_strlcpy(alert->command, proc->cmdline[0] ? proc->cmdline : proc->name,
               sizeof alert->command);
    alert->metric = metric;
    alert->value = value;
    alert->limit = lim->limit;
    return true;
}

bool ms_metric_check(const ms_check_ctx *ctx, const ms_proc_stat *stat,
                     ms_metric metric, ms_metric_state *state,
                     ms_eval_status *status) {
    metric_limit lim;
    double value;
    uint64_t window_start;
    if (!limit_for(&ctx->cfg->limits, metric, &lim) ||
        !value_for(stat, metric, ctx->now_ns, &value, &window_start)) {
        return true;
    }
    ms_metric_input in = {
        .value = value,
        .limit = lim.limit,
        .sustain_ns = lim.sustain_ns,
        .window_start_ns = window_start,
        .now_ns = ctx->now_ns,
        .cooldown_ns = (uint64_t)ctx->cfg->cooldown_sec * MS_NS_PER_SEC,
        .hysteresis_pct = ctx->cfg->hysteresis_pct,
        .one_shot = metric == MS_METRIC_CPUTIME,
    };
    bool fire = ms_metric_step(state, &in);
    if (value > lim.limit) {
        status->exceeding |= MS_METRIC_MASK(metric);
        if (!state->armed) {
            status->alerting |= MS_METRIC_MASK(metric);
        }
    }
    return !fire || push_alert(ctx->alerts, stat->sample, metric, value, &lim);
}
