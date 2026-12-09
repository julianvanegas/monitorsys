#include "core/base/str.h"
#include "core/config/config_parse.h"
#include "core/monitoring/evaluator.h"
#include "test.h"

#define SEC MS_NS_PER_SEC

static const char CONFIG[] = "[general]\n"
                             "cooldown_seg = 0\n"
                             "excluir = systemd\n"
                             "[global]\n"
                             "cpu_pct_max = 80\n"
                             "mem_mb_max = 100\n"
                             "cputime_max_seg = 5\n";

typedef struct {
    ms_config cfg;
    ms_evaluator *ev;
    ms_alert_list alerts;
    ms_proc_sample procs[4];
    ms_proc_stat stats[4];
} fixture;

static void setup(fixture *f) {
    memset(f, 0, sizeof *f);
    ms_error err;
    CHECK(ms_config_parse(CONFIG, strlen(CONFIG), &f->cfg, &err));
    f->ev = ms_evaluator_create();
    ms_alert_list_init(&f->alerts);
}

static void teardown(fixture *f) {
    ms_evaluator_destroy(f->ev);
    ms_alert_list_free(&f->alerts);
    ms_config_free(&f->cfg);
}

static void add(fixture *f, size_t i, int32_t pid, const char *user, const char *name, double cpu,
                uint64_t rss_mb) {
    ms_proc_sample *p = &f->procs[i];
    memset(p, 0, sizeof *p);
    p->key.pid = pid;
    p->key.start_ns = SEC;
    ms_strlcpy(p->user, user, sizeof p->user);
    ms_strlcpy(p->name, name, sizeof p->name);
    p->rss_bytes = rss_mb * MS_BYTES_PER_MB;
    f->stats[i] = (ms_proc_stat){.sample = p, .cpu_pct = cpu, .cpu_valid = true};
}

static bool run(fixture *f, size_t n, uint64_t t) {
    return ms_evaluator_run(f->ev, &f->cfg, f->stats, n, t * SEC, &f->alerts);
}

static void test_alert_fields_and_status(void) {
    fixture f;
    setup(&f);
    add(&f, 0, 10, "bob", "busy", 95, 10);
    add(&f, 1, 11, "bob", "idle", 1, 10);
    CHECK(run(&f, 2, 10));
    CHECK_EQ_INT(f.alerts.count, 1);
    const ms_alert *a = &f.alerts.items[0];
    CHECK_EQ_INT(a->pid, 10);
    CHECK_STR(a->user, "bob");
    CHECK_STR(a->command, "busy");
    CHECK_EQ_INT(a->metric, MS_METRIC_CPU);
    CHECK_NEAR(a->value, 95, 1e-9);
    CHECK_NEAR(a->limit, 80, 1e-9);

    size_t n;
    const ms_eval_status *st = ms_evaluator_status(f.ev, &n);
    CHECK_EQ_INT(n, 2);
    CHECK_EQ_INT(st[0].exceeding, MS_METRIC_MASK(MS_METRIC_CPU));
    CHECK_EQ_INT(st[0].alerting, MS_METRIC_MASK(MS_METRIC_CPU));
    CHECK_EQ_INT(st[1].exceeding, 0);
    teardown(&f);
}

static void test_excluded_process_is_ignored(void) {
    fixture f;
    setup(&f);
    add(&f, 0, 1, "root", "systemd", 500, 5000);
    add(&f, 1, 2, "root", "(sd-pam)", 500, 5000); /* excluido por su ejecutable */
    ms_strlcpy(f.procs[1].exe_name, "systemd", sizeof f.procs[1].exe_name);
    CHECK(run(&f, 2, 10));
    CHECK_EQ_INT(f.alerts.count, 0);
    teardown(&f);
}

static void test_invalid_cpu_is_not_evaluated(void) {
    fixture f;
    setup(&f);
    add(&f, 0, 5, "bob", "x", 500, 1);
    f.stats[0].cpu_valid = false;
    CHECK(run(&f, 1, 10));
    CHECK_EQ_INT(f.alerts.count, 0);
    teardown(&f);
}

static void test_state_survives_reordering_and_is_dropped_on_exit(void) {
    fixture f;
    setup(&f);
    add(&f, 0, 20, "bob", "a", 10, 200); /* alerta de memoria */
    add(&f, 1, 21, "bob", "b", 10, 1);
    CHECK(run(&f, 2, 10));
    CHECK_EQ_INT(f.alerts.count, 1);
    /* Mismos procesos en orden inverso: no se duplica la alerta. */
    ms_proc_stat tmp = f.stats[0];
    f.stats[0] = f.stats[1];
    f.stats[1] = tmp;
    CHECK(run(&f, 2, 12));
    CHECK_EQ_INT(f.alerts.count, 1);
    /* El PID 20 desaparece y un proceso nuevo lo reutiliza: puede alertar. */
    add(&f, 0, 21, "bob", "b", 10, 1);
    CHECK(run(&f, 1, 14));
    add(&f, 1, 20, "bob", "a", 10, 200);
    f.procs[1].key.start_ns = 13 * SEC;
    CHECK(run(&f, 2, 16));
    CHECK_EQ_INT(f.alerts.count, 2);
    teardown(&f);
}

static void test_cputime_alerts_once(void) {
    fixture f;
    setup(&f);
    add(&f, 0, 30, "ana", "job", 10, 1);
    f.procs[0].cpu_time_ns = 6 * SEC;
    CHECK(run(&f, 1, 10));
    f.procs[0].cpu_time_ns = 60 * SEC;
    CHECK(run(&f, 1, 12));
    CHECK_EQ_INT(f.alerts.count, 1);
    CHECK_EQ_INT(f.alerts.items[0].metric, MS_METRIC_CPUTIME);
    teardown(&f);
}

int main(void) {
    RUN_TEST(test_alert_fields_and_status);
    RUN_TEST(test_excluded_process_is_ignored);
    RUN_TEST(test_invalid_cpu_is_not_evaluated);
    RUN_TEST(test_state_survives_reordering_and_is_dropped_on_exit);
    RUN_TEST(test_cputime_alerts_once);
    return ms_test_report("evaluator");
}
