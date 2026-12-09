#include "apps/monitorsys/tui_model.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "apps/monitorsys/format.h"
#include "core/base/buf.h"
#include "core/base/str.h"

/* ---- Orden de las filas; a igualdad de valor, por PID ascendente ---- */

/* Una CPU aún sin medir se ordena como la menor de todas. */
static double cpu_of(const ms_tui_row *r) {
    return r->cpu_valid ? r->cpu_pct : -1.0;
}

static int by_pid(const ms_tui_row *a, const ms_tui_row *b) {
    return (a->pid > b->pid) - (a->pid < b->pid);
}

static int by_key(const ms_tui_row *a, const ms_tui_row *b, ms_sort_key key) {
    switch (key) {
    case MS_SORT_CPU:
        return (cpu_of(a) > cpu_of(b)) - (cpu_of(a) < cpu_of(b));
    case MS_SORT_MEM:
        return (a->rss_bytes > b->rss_bytes) - (a->rss_bytes < b->rss_bytes);
    case MS_SORT_CPUTIME:
        return (a->cpu_time_ns > b->cpu_time_ns) - (a->cpu_time_ns < b->cpu_time_ns);
    case MS_SORT_PID:
    default:
        return by_pid(a, b);
    }
}

/* qsort no admite contexto: un comparador por combinación de clave y sentido. */
#define DEFINE_CMP(name, key, sign)                                                                \
    static int name(const void *pa, const void *pb) {                                              \
        const ms_tui_row *a = *(const ms_tui_row *const *)pa;                                      \
        const ms_tui_row *b = *(const ms_tui_row *const *)pb;                                      \
        int c = (sign) * by_key(a, b, key);                                                        \
        return c != 0 ? c : by_pid(a, b);                                                          \
    }

DEFINE_CMP(cpu_asc, MS_SORT_CPU, 1)
DEFINE_CMP(cpu_desc, MS_SORT_CPU, -1)
DEFINE_CMP(mem_asc, MS_SORT_MEM, 1)
DEFINE_CMP(mem_desc, MS_SORT_MEM, -1)
DEFINE_CMP(pid_asc, MS_SORT_PID, 1)
DEFINE_CMP(pid_desc, MS_SORT_PID, -1)
DEFINE_CMP(time_asc, MS_SORT_CPUTIME, 1)
DEFINE_CMP(time_desc, MS_SORT_CPUTIME, -1)

static void sort_rows(const ms_tui_row **rows, size_t count, ms_sort_key key, bool descending) {
    static int (*const CMP[][2])(const void *, const void *) = {
        [MS_SORT_CPU] = {cpu_asc, cpu_desc},
        [MS_SORT_MEM] = {mem_asc, mem_desc},
        [MS_SORT_PID] = {pid_asc, pid_desc},
        [MS_SORT_CPUTIME] = {time_asc, time_desc},
    };
    qsort(rows, count, sizeof *rows, CMP[key][descending ? 1 : 0]);
}

/* ---- Modelo ---- */

void ms_tui_model_init(ms_tui_model *model) {
    memset(model, 0, sizeof *model);
    model->sort = MS_SORT_CPU;
    model->descending = true;
    model->selected_pid = -1;
}

void ms_tui_model_free(ms_tui_model *model) {
    free(model->rows);
    free(model->view);
    ms_tui_model_init(model);
}

const char *ms_sort_key_name(ms_sort_key key) {
    switch (key) {
    case MS_SORT_MEM:
        return "memoria";
    case MS_SORT_PID:
        return "PID";
    case MS_SORT_CPUTIME:
        return "tiempo de CPU";
    case MS_SORT_CPU:
    default:
        return "%CPU";
    }
}

static void fill_row(ms_tui_row *row, const ms_proc_stat *stat, const ms_eval_status *status) {
    const ms_proc_sample *p = stat->sample;
    row->pid = p->key.pid;
    ms_tui_sanitize(p->user, row->user, sizeof row->user);
    ms_tui_sanitize(p->cmdline[0] ? p->cmdline : p->name, row->command, sizeof row->command);
    row->cpu_pct = stat->cpu_pct;
    row->cpu_valid = stat->cpu_valid;
    row->rss_bytes = p->rss_bytes;
    row->cpu_time_ns = p->cpu_time_ns;
    row->exceeding = status != NULL ? status->exceeding : 0;
    row->alerting = status != NULL ? status->alerting : 0;
}

bool ms_tui_model_load(ms_tui_model *model, const ms_proc_stat *stats,
                       const ms_eval_status *status, size_t count, const ms_sys_totals *sys) {
    size_t need = count > 0 ? count : 1;
    void *rows = ms_buf_grow(model->rows, &model->row_cap, need, sizeof *model->rows);
    if (rows == NULL) {
        return false;
    }
    model->rows = rows;
    model->row_count = count;
    model->exceeding_count = 0;
    model->alerting_count = 0;
    for (size_t i = 0; i < count; i++) {
        fill_row(&model->rows[i], &stats[i], status != NULL ? &status[i] : NULL);
        model->exceeding_count += model->rows[i].exceeding != 0;
        model->alerting_count += model->rows[i].alerting != 0;
    }
    model->sys = *sys;
    return ms_tui_model_refresh(model);
}

static bool contains_ci(const char *haystack, const char *needle) {
    size_t n = strlen(needle);
    for (; *haystack != '\0'; haystack++) {
        size_t i = 0;
        while (i < n && haystack[i] != '\0' &&
               tolower((unsigned char)haystack[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == n) {
            return true;
        }
    }
    return n == 0;
}

static bool visible(const ms_tui_model *model, const ms_tui_row *row) {
    return (model->user_filter[0] == '\0' || strcmp(row->user, model->user_filter) == 0) &&
           (model->text_filter[0] == '\0' || contains_ci(row->command, model->text_filter));
}

static void restore_selection(ms_tui_model *model) {
    for (size_t i = 0; i < model->view_count; i++) {
        if (model->view[i]->pid == model->selected_pid) {
            model->selected = i;
            return;
        }
    }
    if (model->selected >= model->view_count) {
        model->selected = model->view_count > 0 ? model->view_count - 1 : 0;
    }
    model->selected_pid = model->view_count > 0 ? model->view[model->selected]->pid : -1;
}

bool ms_tui_model_refresh(ms_tui_model *model) {
    size_t need = model->row_count > 0 ? model->row_count : 1;
    void *view = ms_buf_grow(model->view, &model->view_cap, need, sizeof *model->view);
    if (view == NULL) {
        return false;
    }
    model->view = view;
    model->view_count = 0;
    for (size_t i = 0; i < model->row_count; i++) {
        if (visible(model, &model->rows[i])) {
            model->view[model->view_count++] = &model->rows[i];
        }
    }
    sort_rows(model->view, model->view_count, model->sort, model->descending);
    restore_selection(model);
    return true;
}

void ms_tui_model_sort_by(ms_tui_model *model, ms_sort_key key) {
    if (model->sort == key) {
        model->descending = !model->descending;
    } else {
        model->sort = key;
        model->descending = key != MS_SORT_PID; /* PID de menor a mayor; el resto, al revés */
    }
    ms_tui_model_refresh(model);
}

void ms_tui_model_set_user_filter(ms_tui_model *model, const char *user) {
    ms_strlcpy(model->user_filter, user, sizeof model->user_filter);
    ms_tui_model_refresh(model);
}

void ms_tui_model_set_text_filter(ms_tui_model *model, const char *text) {
    ms_strlcpy(model->text_filter, text, sizeof model->text_filter);
    ms_tui_model_refresh(model);
}

void ms_tui_model_move(ms_tui_model *model, long delta) {
    if (model->view_count == 0) {
        return;
    }
    long target = (long)model->selected + delta;
    long last = (long)model->view_count - 1;
    model->selected = (size_t)(target < 0 ? 0 : target > last ? last : target);
    model->selected_pid = model->view[model->selected]->pid;
}

void ms_tui_model_scroll(ms_tui_model *model, size_t page) {
    if (page == 0) {
        page = 1;
    }
    if (model->selected < model->top) {
        model->top = model->selected;
    } else if (model->selected >= model->top + page) {
        model->top = model->selected - page + 1;
    }
    if (model->top + page > model->view_count) {
        model->top = model->view_count > page ? model->view_count - page : 0;
    }
}
