#include "core/monitoring/evaluator.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"
#include "core/monitoring/metric_check.h"
#include "core/monitoring/metric_eval.h"
#include "core/monitoring/pidmap.h"

typedef struct {
    ms_proc_key key;
    ms_metric_state metric[MS_METRIC_COUNT];
} track_entry;

struct ms_evaluator {
    track_entry *cur;
    size_t cur_cap;
    track_entry *prev;
    size_t prev_cap;
    ms_pidmap prev_index;
    ms_eval_status *status;
    size_t status_cap;
    size_t count;
};

ms_evaluator *ms_evaluator_create(void) {
    ms_evaluator *ev = calloc(1, sizeof *ev);
    if (ev != NULL) {
        ms_pidmap_init(&ev->prev_index);
    }
    return ev;
}

void ms_evaluator_destroy(ms_evaluator *ev) {
    if (ev == NULL) {
        return;
    }
    free(ev->cur);
    free(ev->prev);
    free(ev->status);
    ms_pidmap_free(&ev->prev_index);
    free(ev);
}

static void load_track(const ms_evaluator *ev, ms_proc_key key, track_entry *out) {
    uint32_t idx;
    if (ms_pidmap_get(&ev->prev_index, key, &idx)) {
        *out = ev->prev[idx];
        return;
    }
    out->key = key;
    for (int m = 0; m < MS_METRIC_COUNT; m++) {
        ms_metric_state_init(&out->metric[m]);
    }
}

/* Los procesos de la lista "excluir" se reconocen por su nombre o por el de su ejecutable. */
static bool is_excluded(const ms_config *cfg, const ms_proc_sample *proc) {
    return ms_name_list_contains(&cfg->exclude, proc->name) ||
           (proc->exe_name[0] != '\0' && ms_name_list_contains(&cfg->exclude, proc->exe_name));
}

static bool evaluate_process(const ms_check_ctx *ctx, const ms_proc_stat *stat,
                             track_entry *track, ms_eval_status *status) {
    memset(status, 0, sizeof *status);
    if (is_excluded(ctx->cfg, stat->sample)) {
        return true;
    }
    for (int m = 0; m < MS_METRIC_COUNT; m++) {
        if (!ms_metric_check(ctx, stat, (ms_metric)m, &track->metric[m], status)) {
            return false;
        }
    }
    return true;
}

static bool reserve(ms_evaluator *ev, size_t count) {
    size_t need = count > 0 ? count : 1;
    void *cur = ms_buf_grow(ev->cur, &ev->cur_cap, need, sizeof *ev->cur);
    if (cur == NULL) {
        return false;
    }
    ev->cur = cur;
    void *status = ms_buf_grow(ev->status, &ev->status_cap, need, sizeof *ev->status);
    if (status == NULL) {
        return false;
    }
    ev->status = status;
    return true;
}

/* Las entradas actuales pasan a ser la generación "anterior" para la siguiente
 * ejecución; los procesos que desaparecieron se descartan al no copiarse. */
static bool commit_generation(ms_evaluator *ev, size_t count) {
    track_entry *tracks = ev->prev;
    size_t cap = ev->prev_cap;
    ev->prev = ev->cur;
    ev->prev_cap = ev->cur_cap;
    ev->cur = tracks;
    ev->cur_cap = cap;
    ev->count = count;
    if (!ms_pidmap_reset(&ev->prev_index, count)) {
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        if (!ms_pidmap_put(&ev->prev_index, ev->prev[i].key, (uint32_t)i)) {
            return false;
        }
    }
    return true;
}

bool ms_evaluator_run(ms_evaluator *ev, const ms_config *cfg, const ms_proc_stat *stats,
                      size_t count, uint64_t now_ns, ms_alert_list *alerts) {
    if (!reserve(ev, count)) {
        return false;
    }
    ms_check_ctx ctx = {.cfg = cfg, .now_ns = now_ns, .alerts = alerts};
    for (size_t i = 0; i < count; i++) {
        load_track(ev, stats[i].sample->key, &ev->cur[i]);
        if (!evaluate_process(&ctx, &stats[i], &ev->cur[i], &ev->status[i])) {
            return false;
        }
    }
    return commit_generation(ev, count);
}

const ms_eval_status *ms_evaluator_status(const ms_evaluator *ev, size_t *count) {
    *count = ev->count;
    return ev->status;
}
