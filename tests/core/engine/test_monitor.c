/*
 * Escenarios de extremo a extremo sobre la plataforma fake: CPU sostenida,
 * ráfagas cortas, cooldown, histéresis y procesos que aparecen y desaparecen.
 */
#include "core/config/config_parse.h"
#include "core/engine/monitor.h"
#include "platform/fake/fake_platform.h"
#include "recording_channel.h"
#include "test.h"

#define SEC MS_NS_PER_SEC
#define GB (1024ULL * MS_BYTES_PER_MB)

typedef struct {
    ms_fake *fake;
    ms_config cfg;
    ms_notifier notifier;
    recording_channel rec;
    ms_monitor *monitor;
    uint64_t first_alert_ns;
} world;

static void setup(world *w, const char *config) {
    memset(w, 0, sizeof *w);
    w->fake = ms_fake_create();
    ms_error err;
    CHECK(ms_config_parse(config, strlen(config), &w->cfg, &err));
    recording_channel_init(&w->rec);
    ms_notifier_init(&w->notifier);
    ms_notifier_add(&w->notifier, recording_channel_as_channel(&w->rec, "registro"));
    w->monitor = ms_monitor_create(&w->notifier);
    CHECK(w->monitor != NULL);
    CHECK(ms_monitor_tick(w->monitor, &w->cfg, &err)); /* muestra de referencia */
}

static void teardown(world *w) {
    ms_monitor_destroy(w->monitor);
    ms_notifier_destroy(&w->notifier);
    recording_channel_free(&w->rec);
    ms_config_free(&w->cfg);
    ms_fake_destroy(w->fake);
}

/* Ejecuta el monitor en cada intervalo durante `seconds`; devuelve las alertas generadas. */
static size_t run_for(world *w, uint64_t seconds) {
    size_t before = w->rec.received.count;
    uint64_t step = w->cfg.interval_sec;
    for (uint64_t t = 0; t < seconds; t += step) {
        ms_fake_advance(w->fake, step * SEC);
        ms_error err;
        CHECK(ms_monitor_tick(w->monitor, &w->cfg, &err));
        if (w->first_alert_ns == 0 && w->rec.received.count > 0) {
            w->first_alert_ns = ms_fake_now(w->fake);
        }
    }
    return w->rec.received.count - before;
}

static const char CPU_CONFIG[] = "[general]\nintervalo_seg = 2\ncooldown_seg = 600\n"
                                 "histeresis_pct = 10\n[global]\ncpu_pct_max = 80\n"
                                 "cpu_sostenido_seg = 30\n";

static void test_sustained_cpu_alert_between_30_and_32s(void) {
    world w;
    setup(&w, CPU_CONFIG);
    ms_fake_advance(w.fake, SEC); /* empieza entre dos muestras */
    ms_fake_spawn(w.fake, 100, "bob", "burn");
    ms_fake_set_cpu_load(w.fake, 100, 100);
    uint64_t started = ms_fake_now(w.fake);
    CHECK_EQ_INT(run_for(&w, 40), 1);
    double elapsed = (double)(w.first_alert_ns - started) / (double)SEC;
    CHECK(elapsed >= 30.0 && elapsed <= 32.0);

    const ms_alert *a = &w.rec.received.items[0];
    CHECK_EQ_INT(a->pid, 100);
    CHECK_STR(a->host, "fake-host");
    CHECK_STR(a->user, "bob");
    CHECK_STR(a->command, "burn");
    CHECK(a->wall_time_s > 0);
    CHECK_EQ_INT(a->metric, MS_METRIC_CPU);
    CHECK_NEAR(a->limit, 80.0, 1e-9);
    teardown(&w);
}

static void test_short_burst_does_not_alert(void) {
    world w;
    setup(&w, CPU_CONFIG);
    ms_fake_spawn(w.fake, 100, "bob", "burn");
    ms_fake_set_cpu_load(w.fake, 100, 100);
    CHECK_EQ_INT(run_for(&w, 20), 0);
    ms_fake_set_cpu_load(w.fake, 100, 0);
    CHECK_EQ_INT(run_for(&w, 60), 0);
    teardown(&w);
}

static void test_cooldown_single_alert_over_10_minutes(void) {
    world w;
    setup(&w, CPU_CONFIG);
    ms_fake_spawn(w.fake, 100, "bob", "burn");
    ms_fake_set_cpu_load(w.fake, 100, 100);
    CHECK_EQ_INT(run_for(&w, 600), 1);
    teardown(&w);
}

static void test_hysteresis(void) {
    world w;
    setup(&w, "[general]\ncooldown_seg = 0\nhisteresis_pct = 10\n[global]\ncpu_pct_max = 80\n");
    ms_fake_spawn(w.fake, 100, "bob", "burn");
    ms_fake_set_cpu_load(w.fake, 100, 100);
    CHECK_EQ_INT(run_for(&w, 4), 1);
    ms_fake_set_cpu_load(w.fake, 100, 75);
    run_for(&w, 4);
    ms_fake_set_cpu_load(w.fake, 100, 100);
    CHECK_EQ_INT(run_for(&w, 4), 0);
    ms_fake_set_cpu_load(w.fake, 100, 65);
    run_for(&w, 4);
    ms_fake_set_cpu_load(w.fake, 100, 100);
    CHECK_EQ_INT(run_for(&w, 4), 1);
    teardown(&w);
}

static void test_process_churn(void) {
    world w;
    setup(&w, "[global]\ncpu_pct_max = 50\nmem_mb_max = 1\n");
    int32_t next_pid = 1000;
    for (int cycle = 0; cycle < 30; cycle++) {
        for (int i = 0; i < 1000; i++) {
            ms_fake_kill(w.fake, next_pid - 1000 + i);
        }
        for (int i = 0; i < 1000; i++) {
            ms_fake_spawn(w.fake, next_pid + i, "bob", "short");
            ms_fake_set_cpu_load(w.fake, next_pid + i, i % 2 ? 90 : 10);
        }
        next_pid += 1000;
        run_for(&w, 2);
    }
    CHECK_EQ_INT(ms_fake_process_count(w.fake), 1000);
    const ms_proc_stat *stats;
    const ms_eval_status *status;
    CHECK_EQ_INT(ms_monitor_processes(w.monitor, &stats, &status), 1000);
    teardown(&w);
}

static void test_read_failure_is_reported(void) {
    world w;
    setup(&w, "");
    ms_fake_fail_reads(w.fake, true);
    ms_error err = {0};
    CHECK(!ms_monitor_tick(w.monitor, &w.cfg, &err));
    CHECK_CONTAINS(err.msg, "procesos");
    teardown(&w);
}

int main(void) {
    RUN_TEST(test_sustained_cpu_alert_between_30_and_32s);
    RUN_TEST(test_short_burst_does_not_alert);
    RUN_TEST(test_cooldown_single_alert_over_10_minutes);
    RUN_TEST(test_hysteresis);
    RUN_TEST(test_process_churn);
    RUN_TEST(test_read_failure_is_reported);
    return ms_test_report("monitor");
}
