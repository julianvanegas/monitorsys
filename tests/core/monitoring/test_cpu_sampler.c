#include "core/monitoring/cpu_sampler.h"
#include "test.h"

#define SEC MS_NS_PER_SEC

static void set_procs(ms_proc_list *list, size_t n, const int32_t *pids, const uint64_t *starts,
                      const uint64_t *cpu) {
    ms_proc_list_clear(list);
    for (size_t i = 0; i < n; i++) {
        ms_proc_sample *p = ms_proc_list_push(list);
        p->key.pid = pids[i];
        p->key.start_ns = starts[i];
        p->cpu_time_ns = cpu[i];
    }
}

static void test_first_cycle_has_no_rate(void) {
    ms_cpu_sampler *s = ms_cpu_sampler_create();
    ms_proc_list list;
    ms_proc_list_init(&list);
    set_procs(&list, 1, (int32_t[]){1}, (uint64_t[]){1 * SEC}, (uint64_t[]){5 * SEC});
    const ms_proc_stat *st = ms_cpu_sampler_update(s, &list, 100 * SEC);
    CHECK(st != NULL && !st[0].cpu_valid);
    ms_proc_list_free(&list);
    ms_cpu_sampler_destroy(s);
}

static void test_rate_between_samples(void) { /* un núcleo completo = 100 % */
    ms_cpu_sampler *s = ms_cpu_sampler_create();
    ms_proc_list list;
    ms_proc_list_init(&list);
    int32_t pids[] = {1, 2};
    uint64_t starts[] = {1 * SEC, 1 * SEC};
    set_procs(&list, 2, pids, starts, (uint64_t[]){10 * SEC, 0});
    ms_cpu_sampler_update(s, &list, 100 * SEC);
    set_procs(&list, 2, pids, starts, (uint64_t[]){12 * SEC, SEC / 2});
    const ms_proc_stat *st = ms_cpu_sampler_update(s, &list, 102 * SEC);
    CHECK(st[0].cpu_valid);
    CHECK_NEAR(st[0].cpu_pct, 100.0, 1e-6);
    CHECK_NEAR(st[1].cpu_pct, 25.0, 1e-6);
    CHECK_EQ_INT(st[0].window_start_ns, 100 * SEC);
    ms_proc_list_free(&list);
    ms_cpu_sampler_destroy(s);
}

static void test_new_process_measured_since_start(void) {
    ms_cpu_sampler *s = ms_cpu_sampler_create();
    ms_proc_list list;
    ms_proc_list_init(&list);
    set_procs(&list, 1, (int32_t[]){1}, (uint64_t[]){1 * SEC}, (uint64_t[]){0});
    ms_cpu_sampler_update(s, &list, 100 * SEC);
    set_procs(&list, 2, (int32_t[]){1, 9}, (uint64_t[]){1 * SEC, 101 * SEC},
              (uint64_t[]){0, 2 * SEC});
    const ms_proc_stat *st = ms_cpu_sampler_update(s, &list, 102 * SEC);
    CHECK(st[1].cpu_valid);
    CHECK_NEAR(st[1].cpu_pct, 200.0, 1e-6);
    CHECK_EQ_INT(st[1].window_start_ns, 101 * SEC);
    ms_proc_list_free(&list);
    ms_cpu_sampler_destroy(s);
}

static void test_reused_pid_is_a_new_process(void) {
    ms_cpu_sampler *s = ms_cpu_sampler_create();
    ms_proc_list list;
    ms_proc_list_init(&list);
    set_procs(&list, 1, (int32_t[]){7}, (uint64_t[]){1 * SEC}, (uint64_t[]){50 * SEC});
    ms_cpu_sampler_update(s, &list, 100 * SEC);
    /* El PID 7 murió y se reutilizó: un tiempo de CPU menor no debe dar basura. */
    set_procs(&list, 1, (int32_t[]){7}, (uint64_t[]){101 * SEC}, (uint64_t[]){SEC / 10});
    const ms_proc_stat *st = ms_cpu_sampler_update(s, &list, 102 * SEC);
    CHECK(st[0].cpu_valid);
    CHECK_NEAR(st[0].cpu_pct, 10.0, 1e-6);
    ms_proc_list_free(&list);
    ms_cpu_sampler_destroy(s);
}

static void test_vanished_processes_and_empty_list(void) {
    ms_cpu_sampler *s = ms_cpu_sampler_create();
    ms_proc_list list;
    ms_proc_list_init(&list);
    set_procs(&list, 1, (int32_t[]){3}, (uint64_t[]){1 * SEC}, (uint64_t[]){SEC});
    CHECK(ms_cpu_sampler_update(s, &list, 10 * SEC) != NULL);
    ms_proc_list_clear(&list);
    CHECK(ms_cpu_sampler_update(s, &list, 12 * SEC) != NULL);
    ms_proc_list_free(&list);
    ms_cpu_sampler_destroy(s);
}

int main(void) {
    RUN_TEST(test_first_cycle_has_no_rate);
    RUN_TEST(test_rate_between_samples);
    RUN_TEST(test_new_process_measured_since_start);
    RUN_TEST(test_reused_pid_is_a_new_process);
    RUN_TEST(test_vanished_processes_and_empty_list);
    return ms_test_report("cpu_sampler");
}
