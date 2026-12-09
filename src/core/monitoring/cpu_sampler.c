#include "core/monitoring/cpu_sampler.h"

#include <stdlib.h>

#include "core/base/buf.h"
#include "core/monitoring/pidmap.h"

typedef struct {
    ms_proc_key key;
    uint64_t cpu_time_ns;
} prev_entry;

struct ms_cpu_sampler {
    prev_entry *prev;
    size_t prev_cap;
    ms_pidmap prev_index;
    uint64_t prev_ns;
    bool has_prev;
    ms_proc_stat *stats;
    size_t stats_cap;
};

ms_cpu_sampler *ms_cpu_sampler_create(void) {
    ms_cpu_sampler *sampler = calloc(1, sizeof *sampler);
    if (sampler != NULL) {
        ms_pidmap_init(&sampler->prev_index);
    }
    return sampler;
}

void ms_cpu_sampler_destroy(ms_cpu_sampler *sampler) {
    if (sampler == NULL) {
        return;
    }
    free(sampler->prev);
    free(sampler->stats);
    ms_pidmap_free(&sampler->prev_index);
    free(sampler);
}

static void set_rate(ms_proc_stat *stat, uint64_t cpu_delta, uint64_t wall_delta,
                     uint64_t window_start) {
    stat->cpu_pct = (double)cpu_delta / (double)wall_delta * 100.0;
    stat->cpu_valid = true;
    stat->window_start_ns = window_start;
}

static void measure(const ms_cpu_sampler *sampler, const ms_proc_sample *proc, uint64_t now,
                    ms_proc_stat *stat) {
    stat->sample = proc;
    stat->cpu_pct = 0.0;
    stat->cpu_valid = false;
    stat->window_start_ns = now;
    if (!sampler->has_prev) {
        return;
    }
    uint32_t idx;
    if (ms_pidmap_get(&sampler->prev_index, proc->key, &idx)) {
        const prev_entry *prev = &sampler->prev[idx];
        if (now > sampler->prev_ns && proc->cpu_time_ns >= prev->cpu_time_ns) {
            set_rate(stat, proc->cpu_time_ns - prev->cpu_time_ns, now - sampler->prev_ns,
                     sampler->prev_ns);
        }
    } else if (proc->key.start_ns > 0 && proc->key.start_ns < now) {
        set_rate(stat, proc->cpu_time_ns, now - proc->key.start_ns, proc->key.start_ns);
    }
}

static bool remember(ms_cpu_sampler *sampler, const ms_proc_list *list, uint64_t now) {
    size_t need = list->count > 0 ? list->count : 1;
    void *prev = ms_buf_grow(sampler->prev, &sampler->prev_cap, need, sizeof *sampler->prev);
    if (prev == NULL || !ms_pidmap_reset(&sampler->prev_index, list->count)) {
        return false;
    }
    sampler->prev = prev;
    for (size_t i = 0; i < list->count; i++) {
        sampler->prev[i].key = list->items[i].key;
        sampler->prev[i].cpu_time_ns = list->items[i].cpu_time_ns;
        if (!ms_pidmap_put(&sampler->prev_index, list->items[i].key, (uint32_t)i)) {
            return false;
        }
    }
    sampler->prev_ns = now;
    sampler->has_prev = true;
    return true;
}

const ms_proc_stat *ms_cpu_sampler_update(ms_cpu_sampler *sampler, const ms_proc_list *list,
                                          uint64_t now_ns) {
    size_t need = list->count > 0 ? list->count : 1;
    void *stats = ms_buf_grow(sampler->stats, &sampler->stats_cap, need, sizeof *sampler->stats);
    if (stats == NULL) {
        return NULL;
    }
    sampler->stats = stats;
    for (size_t i = 0; i < list->count; i++) {
        measure(sampler, &list->items[i], now_ns, &sampler->stats[i]);
    }
    return remember(sampler, list, now_ns) ? sampler->stats : NULL;
}
