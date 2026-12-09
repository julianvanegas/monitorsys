#include "core/engine/monitor.h"

#include <stdlib.h>

#include "core/base/str.h"
#include "core/contract/platform.h"
#include "core/contract/proc_list.h"
#include "core/monitoring/alert.h"

struct ms_monitor {
    ms_notifier *notifier;
    ms_proc_list procs;
    ms_sys_totals system;
    ms_cpu_sampler *sampler;
    ms_evaluator *evaluator;
    ms_alert_list alerts;
    const ms_proc_stat *stats;
    size_t count;
    char host[MS_HOST_MAX];
};

static void resolve_host(ms_monitor *monitor) {
    if (!ms_env_hostname(monitor->host, sizeof monitor->host)) {
        ms_strlcpy(monitor->host, "desconocido", sizeof monitor->host);
    }
}

ms_monitor *ms_monitor_create(ms_notifier *notifier) {
    ms_monitor *monitor = calloc(1, sizeof *monitor);
    if (monitor == NULL) {
        return NULL;
    }
    monitor->notifier = notifier;
    ms_proc_list_init(&monitor->procs);
    ms_alert_list_init(&monitor->alerts);
    monitor->sampler = ms_cpu_sampler_create();
    monitor->evaluator = ms_evaluator_create();
    if (monitor->sampler == NULL || monitor->evaluator == NULL) {
        ms_monitor_destroy(monitor);
        return NULL;
    }
    resolve_host(monitor);
    return monitor;
}

void ms_monitor_destroy(ms_monitor *monitor) {
    if (monitor == NULL) {
        return;
    }
    ms_cpu_sampler_destroy(monitor->sampler);
    ms_evaluator_destroy(monitor->evaluator);
    ms_proc_list_free(&monitor->procs);
    ms_alert_list_free(&monitor->alerts);
    free(monitor);
}

static bool collect(ms_monitor *monitor, ms_error *err) {
    ms_proc_list_clear(&monitor->procs);
    if (!ms_proc_read_all(&monitor->procs)) {
        ms_error_set(err, 0, "no se pudo leer la tabla de procesos");
        return false;
    }
    if (!ms_sys_read_totals(&monitor->system)) {
        ms_error_set(err, 0, "no se pudieron leer los totales del sistema");
        return false;
    }
    return true;
}

static void stamp_alerts(ms_monitor *monitor) {
    int64_t now = ms_clock_wall_s();
    for (size_t i = 0; i < monitor->alerts.count; i++) {
        monitor->alerts.items[i].wall_time_s = now;
        ms_strlcpy(monitor->alerts.items[i].host, monitor->host, MS_HOST_MAX);
    }
}

bool ms_monitor_tick(ms_monitor *monitor, const ms_config *cfg, ms_error *err) {
    monitor->stats = NULL;
    monitor->count = 0;
    if (!collect(monitor, err)) {
        return false;
    }
    uint64_t now = ms_clock_now_ns();
    const ms_proc_stat *stats = ms_cpu_sampler_update(monitor->sampler, &monitor->procs, now);
    ms_alert_list_clear(&monitor->alerts);
    if (stats == NULL || !ms_evaluator_run(monitor->evaluator, cfg, stats, monitor->procs.count,
                                           now, &monitor->alerts)) {
        ms_error_set(err, 0, "memoria insuficiente durante la evaluación");
        return false;
    }
    monitor->stats = stats;
    monitor->count = monitor->procs.count;
    stamp_alerts(monitor);
    if (monitor->notifier != NULL) {
        ms_notifier_dispatch(monitor->notifier, monitor->alerts.items, monitor->alerts.count);
    }
    return true;
}

size_t ms_monitor_processes(const ms_monitor *monitor, const ms_proc_stat **stats,
                            const ms_eval_status **status) {
    size_t ignored;
    *stats = monitor->stats;
    *status = monitor->count > 0 ? ms_evaluator_status(monitor->evaluator, &ignored) : NULL;
    return monitor->count;
}

const ms_sys_totals *ms_monitor_system(const ms_monitor *monitor) {
    return &monitor->system;
}
