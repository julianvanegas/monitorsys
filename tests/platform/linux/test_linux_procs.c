/*
 * Plataforma Linux contra el kernel real: % de CPU de un proceso ocupado,
 * RSS frente a VmRSS, nombres raros y tolerancia a procesos efímeros.
 */
#include <signal.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "core/contract/platform.h"
#include "core/monitoring/cpu_sampler.h"
#include "test.h"


static void sleep_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    while (nanosleep(&ts, &ts) != 0) {
    }
}

static bool read_list(ms_proc_list *list) {
    ms_proc_list_clear(list);
    return ms_proc_read_all(list);
}

static const ms_proc_sample *find_pid(const ms_proc_list *list, pid_t pid) {
    for (size_t i = 0; i < list->count; i++) {
        if (list->items[i].key.pid == pid) {
            return &list->items[i];
        }
    }
    return NULL;
}

/* Crea un hijo que se renombra, avisa de que está listo y luego gira o duerme. */
static pid_t spawn_child(const char *name, bool busy) {
    int ready[2];
    if (pipe(ready) != 0) {
        return -1;
    }
    pid_t pid = fork();
    if (pid == 0) {
        close(ready[0]);
        prctl(PR_SET_NAME, name, 0, 0, 0);
        (void)!write(ready[1], "x", 1);
        volatile unsigned long spin = 0;
        for (;;) {
            if (busy) {
                spin++;
            } else {
                pause();
            }
        }
    }
    close(ready[1]);
    char c;
    (void)!read(ready[0], &c, 1);
    close(ready[0]);
    return pid;
}

static void stop_child(pid_t pid) {
    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
}

/* Tiempo en CPU según el planificador del kernel (primer campo de schedstat, ns):
 * referencia independiente de /proc/<pid>/stat, como la que usaría top. */
static uint64_t schedstat_ns(pid_t pid) {
    char path[64];
    unsigned long long ns = 0;
    snprintf(path, sizeof path, "/proc/%d/schedstat", (int)pid);
    FILE *f = fopen(path, "r");
    if (f != NULL) {
        if (fscanf(f, "%llu", &ns) != 1) {
            ns = 0;
        }
        fclose(f);
    }
    return (uint64_t)ns;
}

static double child_pct(const ms_proc_stat *stats, size_t count, pid_t child) {
    for (size_t i = 0; i < count; i++) {
        if (stats[i].sample->key.pid == child) {
            return stats[i].cpu_pct;
        }
    }
    return -1;
}

/* El % medido coincide con la referencia del kernel (±5 puntos) y, sin
 * competencia por la CPU, un proceso que ocupa un núcleo ronda el 100 %. */
static void test_busy_process_matches_kernel_accounting(void) {
    pid_t child = spawn_child("busy-loop", true);
    CHECK(child > 0);
    ms_cpu_sampler *sampler = ms_cpu_sampler_create();
    ms_proc_list list;
    ms_proc_list_init(&list);

    CHECK(read_list(&list));
    uint64_t t0 = ms_clock_now_ns();
    uint64_t ref0 = schedstat_ns(child);
    ms_cpu_sampler_update(sampler, &list, t0);
    sleep_ms(2000);
    CHECK(read_list(&list));
    uint64_t t1 = ms_clock_now_ns();
    uint64_t ref1 = schedstat_ns(child);
    double pct = child_pct(ms_cpu_sampler_update(sampler, &list, t1), list.count, child);
    double ref = (double)(ref1 - ref0) / (double)(t1 - t0) * 100.0;

    fprintf(stderr, "CPU medida = %.1f%%, referencia del kernel = %.1f%%\n", pct, ref);
    CHECK(pct >= 0.0);
    CHECK(fabs(pct - ref) <= 5.0);
    if (ref >= 95.0) {
        CHECK(pct >= 95.0 && pct <= 105.0);
    }

    ms_proc_list_free(&list);
    ms_cpu_sampler_destroy(sampler);
    stop_child(child);
}

static uint64_t vmrss_bytes(void) {
    FILE *f = fopen("/proc/self/status", "r");
    char line[256];
    unsigned long long kb = 0;
    while (f != NULL && fgets(line, sizeof line, f) != NULL) {
        if (sscanf(line, "VmRSS: %llu kB", &kb) == 1) {
            break;
        }
    }
    if (f != NULL) {
        fclose(f);
    }
    return (uint64_t)kb * 1024;
}

static void test_rss_matches_vmrss(void) {
    size_t size = 64u * 1024 * 1024;
    char *block = malloc(size);
    CHECK(block != NULL);
    if (block == NULL) {
        return;
    }
    memset(block, 1, size);
    ms_proc_list list;
    ms_proc_list_init(&list);
    CHECK(read_list(&list));
    uint64_t reference = vmrss_bytes();
    const ms_proc_sample *self = find_pid(&list, getpid());
    CHECK(self != NULL);
    if (self != NULL && reference > 0) {
        double diff = (double)self->rss_bytes - (double)reference;
        double rel = (diff < 0 ? -diff : diff) / (double)reference;
        fprintf(stderr, "RSS %llu, VmRSS %llu, diferencia %.3f%%\n",
                (unsigned long long)self->rss_bytes, (unsigned long long)reference, rel * 100);
        CHECK(rel < 0.02);
        CHECK(self->rss_bytes >= size);
    }
    ms_proc_list_free(&list);
    free(block);
}

static void test_odd_name_read_correctly(void) {
    pid_t child = spawn_child("a) b (c", false);
    ms_proc_list list;
    ms_proc_list_init(&list);
    CHECK(read_list(&list));
    const ms_proc_sample *p = find_pid(&list, child);
    CHECK(p != NULL);
    if (p != NULL) {
        CHECK_STR(p->name, "a) b (c");
        CHECK(p->key.start_ns > 0);
        CHECK(p->rss_bytes > 0);
        CHECK(p->user[0] != '\0');
        CHECK(p->cmdline[0] != '\0');
    }
    ms_proc_list_free(&list);
    stop_child(child);
}

static void test_self_identity(void) {
    ms_proc_list list;
    ms_proc_list_init(&list);
    CHECK(read_list(&list));
    CHECK(list.count > 1);
    const ms_proc_sample *self = find_pid(&list, getpid());
    CHECK(self != NULL);
    if (self != NULL) {
        CHECK(self->exe_name[0] != '\0'); /* bajo Valgrind, argv[0] es el de valgrind */
        CHECK(strchr(self->exe_name, '/') == NULL);
        CHECK(self->key.start_ns <= ms_clock_now_ns());
        CHECK(geteuid() != 0 || strcmp(self->user, "root") == 0);
    }
    ms_proc_list_free(&list);
}

static void test_churn_while_reading(void) {
    ms_proc_list list;
    ms_proc_list_init(&list);
    for (int round = 0; round < 20; round++) {
        for (int i = 0; i < 20; i++) {
            if (fork() == 0) {
                _exit(0);
            }
        }
        CHECK(read_list(&list));
        while (waitpid(-1, NULL, WNOHANG) > 0) {
        }
    }
    while (waitpid(-1, NULL, 0) > 0) {
    }
    ms_proc_list_free(&list);
}

static void test_system_totals_and_env(void) {
    ms_sys_totals sys;
    CHECK(ms_sys_read_totals(&sys));
    CHECK(sys.cpu_count >= 1);
    CHECK(sys.mem_total_bytes > 0);
    CHECK(sys.mem_free_bytes <= sys.mem_total_bytes);
    char host[MS_HOST_MAX];
    CHECK(ms_env_hostname(host, sizeof host));
    CHECK(host[0] != '\0');
    CHECK_STR(ms_env_config_dir(), "/etc/monitorsys");
    CHECK_STR(ms_env_pid_file(), "/run/monitorsys.pid");
    CHECK(ms_env_is_admin() == (geteuid() == 0));
    CHECK(ms_clock_wall_s() > 1700000000);
}

int main(void) {
    if (!ms_platform_init()) {
        fprintf(stderr, "no se pudo crear la plataforma Linux\n");
        return 1;
    }
    RUN_TEST(test_self_identity);
    RUN_TEST(test_odd_name_read_correctly);
    RUN_TEST(test_rss_matches_vmrss);
    RUN_TEST(test_busy_process_matches_kernel_accounting);
    RUN_TEST(test_churn_while_reading);
    RUN_TEST(test_system_totals_and_env);
    ms_platform_shutdown();
    return ms_test_report("linux_procs");
}
