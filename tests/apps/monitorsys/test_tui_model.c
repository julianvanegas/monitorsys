/* Modelo de la TUI: orden, filtros y selección que sigue al mismo PID. */
#include "apps/monitorsys/tui_model.h"
#include "core/base/str.h"
#include "test.h"

#define N 4

typedef struct {
    ms_proc_sample samples[N];
    ms_proc_stat stats[N];
    ms_eval_status status[N];
    ms_sys_totals sys;
} data;

static void add(data *d, int i, int32_t pid, const char *user, const char *cmd, double cpu,
                uint64_t rss, uint64_t cputime, uint8_t exceeding) {
    memset(&d->samples[i], 0, sizeof d->samples[i]);
    d->samples[i].key.pid = pid;
    ms_strlcpy(d->samples[i].user, user, sizeof d->samples[i].user);
    ms_strlcpy(d->samples[i].cmdline, cmd, sizeof d->samples[i].cmdline);
    d->samples[i].rss_bytes = rss;
    d->samples[i].cpu_time_ns = cputime;
    d->stats[i] = (ms_proc_stat){&d->samples[i], cpu, true, 0};
    d->status[i] = (ms_eval_status){exceeding, 0};
}

static void build(data *d) {
    memset(d, 0, sizeof *d);
    add(d, 0, 30, "ana", "postgres -D /data", 50, 300, 9, 0);
    add(d, 1, 10, "bob", "python3 train.py", 150, 100, 5, 1);
    add(d, 2, 20, "ana", "bash", 0, 900, 1, 0);
    add(d, 3, 40, "root", "sshd: ana [priv]", 5, 50, 7, 0);
    d->sys.cpu_count = 4;
}

static int32_t pid_at(const ms_tui_model *m, size_t i) {
    return i < m->view_count ? m->view[i]->pid : -1;
}

static void test_sorting(void) {
    data d;
    build(&d);
    ms_tui_model m;
    ms_tui_model_init(&m);
    CHECK(ms_tui_model_load(&m, d.stats, d.status, N, &d.sys));
    CHECK_EQ_INT(pid_at(&m, 0), 10); /* %CPU, mayor primero */
    ms_tui_model_sort_by(&m, MS_SORT_MEM);
    CHECK_EQ_INT(pid_at(&m, 0), 20);
    ms_tui_model_sort_by(&m, MS_SORT_MEM); /* misma tecla: invierte */
    CHECK_EQ_INT(pid_at(&m, 0), 40);
    ms_tui_model_sort_by(&m, MS_SORT_PID);
    CHECK_EQ_INT(pid_at(&m, 0), 10); /* PID, menor primero */
    ms_tui_model_sort_by(&m, MS_SORT_CPUTIME);
    CHECK_EQ_INT(pid_at(&m, 0), 30);
    CHECK_EQ_INT(m.exceeding_count, 1);
    ms_tui_model_free(&m);
}

static void test_filters(void) {
    data d;
    build(&d);
    ms_tui_model m;
    ms_tui_model_init(&m);
    ms_tui_model_load(&m, d.stats, d.status, N, &d.sys);
    ms_tui_model_set_user_filter(&m, "ana");
    CHECK_EQ_INT(m.view_count, 2);
    ms_tui_model_set_text_filter(&m, "POSTGRES"); /* sin distinguir mayúsculas */
    CHECK_EQ_INT(m.view_count, 1);
    CHECK_EQ_INT(pid_at(&m, 0), 30);
    ms_tui_model_set_user_filter(&m, ""); /* un filtro vacío lo quita */
    ms_tui_model_set_text_filter(&m, "ana"); /* "sshd: ana [priv]" */
    CHECK_EQ_INT(m.view_count, 1);
    ms_tui_model_set_text_filter(&m, "");
    CHECK_EQ_INT(m.view_count, N);
    ms_tui_model_set_user_filter(&m, "nadie");
    CHECK_EQ_INT(m.view_count, 0);
    ms_tui_model_move(&m, 1); /* vista vacía: no falla */
    ms_tui_model_free(&m);
}

static void test_selection_follows_pid(void) {
    data d;
    build(&d);
    ms_tui_model m;
    ms_tui_model_init(&m);
    ms_tui_model_load(&m, d.stats, d.status, N, &d.sys);
    ms_tui_model_move(&m, 2); /* tercera fila por %CPU: PID 40 */
    CHECK_EQ_INT(m.selected_pid, 40);
    d.stats[3].cpu_pct = 500; /* en el siguiente ciclo sube al primer puesto */
    ms_tui_model_load(&m, d.stats, d.status, N, &d.sys);
    CHECK_EQ_INT(m.selected, 0);
    CHECK_EQ_INT(m.selected_pid, 40);
    ms_tui_model_move(&m, -10);
    CHECK_EQ_INT(m.selected, 0);
    ms_tui_model_move(&m, 10);
    CHECK_EQ_INT(m.selected, 3);
    ms_tui_model_scroll(&m, 2); /* con 2 filas visibles, la última obliga a desplazar */
    CHECK_EQ_INT(m.top, 2);
    /* El proceso seleccionado termina: la selección queda en una fila válida. */
    ms_tui_model_load(&m, d.stats, d.status, 2, &d.sys);
    CHECK(m.selected < m.view_count);
    ms_tui_model_free(&m);
}

int main(void) {
    RUN_TEST(test_sorting);
    RUN_TEST(test_filters);
    RUN_TEST(test_selection_follows_pid);
    return ms_test_report("tui_model");
}
