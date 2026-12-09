/*
 * Ejecutor Linux: los trabajos corren en otro hilo y en orden, submit no
 * bloquea aunque el trabajo en curso tarde, la cola llena se rechaza y al
 * detenerse se descartan los pendientes sin fugas.
 */
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <unistd.h>

#include "platform/linux/linux_parts.h"
#include "test.h"

static atomic_int ran;
static atomic_int discarded;
static atomic_int order_ok;
static atomic_int last_seen;
static atomic_int gate_open;
static pthread_t main_thread;
static atomic_int ran_off_main;

static void sleep_ms(long ms) {
    struct timespec ts = {ms / 1000, (ms % 1000) * 1000000L};
    nanosleep(&ts, NULL);
}

static void run_job(void *job) {
    int id = (int)(long)job;
    if (id == 0) { /* el primero espera a que el test abra la puerta */
        while (!atomic_load(&gate_open)) {
            sleep_ms(1);
        }
    }
    if (id != atomic_load(&last_seen) + 1 && id != 0) {
        atomic_store(&order_ok, 0);
    }
    atomic_store(&last_seen, id);
    atomic_fetch_add(&ran_off_main, !pthread_equal(pthread_self(), main_thread));
    atomic_fetch_add(&ran, 1);
}

static void discard_job(void *job) {
    (void)job;
    atomic_fetch_add(&discarded, 1);
}

static void reset(void) {
    atomic_store(&ran, 0);
    atomic_store(&discarded, 0);
    atomic_store(&order_ok, 1);
    atomic_store(&last_seen, 0);
    atomic_store(&gate_open, 0);
    atomic_store(&ran_off_main, 0);
    main_thread = pthread_self();
}

static void test_runs_in_background_in_order(void) {
    reset();
    ms_linux_executor_init();
    for (long i = 0; i < 10; i++) {
        CHECK(ms_executor_submit(run_job, discard_job, (void *)i)); /* no bloquea */
    }
    CHECK_EQ_INT(atomic_load(&ran), 0); /* el primero está retenido */
    atomic_store(&gate_open, 1);
    for (int i = 0; i < 2000 && atomic_load(&ran) < 10; i++) {
        sleep_ms(1);
    }
    CHECK_EQ_INT(atomic_load(&ran), 10);
    CHECK_EQ_INT(atomic_load(&ran_off_main), 10);
    CHECK(atomic_load(&order_ok));
    ms_linux_executor_stop();
}

static void test_full_queue_and_stop_discards(void) {
    reset();
    ms_linux_executor_init();
    CHECK(ms_executor_submit(run_job, discard_job, (void *)0L)); /* ocupa el hilo */
    sleep_ms(20);
    int accepted = 0;
    for (long i = 1; i <= MS_LINUX_EXECUTOR_CAPACITY + 5; i++) {
        accepted += ms_executor_submit(run_job, discard_job, (void *)i);
    }
    CHECK_EQ_INT(accepted, MS_LINUX_EXECUTOR_CAPACITY);
    atomic_store(&gate_open, 1); /* deja terminar el trabajo en curso */
    ms_linux_executor_stop();
    CHECK_EQ_INT(atomic_load(&ran) + atomic_load(&discarded), MS_LINUX_EXECUTOR_CAPACITY + 1);
    CHECK(atomic_load(&discarded) > 0);
}

static void test_stop_without_jobs(void) {
    ms_linux_executor_init();
    ms_linux_executor_stop(); /* no hay hilo que esperar */
    CHECK(1);
}

int main(void) {
    RUN_TEST(test_runs_in_background_in_order);
    RUN_TEST(test_full_queue_and_stop_discards);
    RUN_TEST(test_stop_without_jobs);
    return ms_test_report("linux_executor");
}
