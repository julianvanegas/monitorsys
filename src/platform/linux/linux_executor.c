/*
 * Ejecutor en Linux: un único hilo de fondo (pthread) y una cola acotada. El
 * hilo se crea con el primer trabajo, así que hereda las señales bloqueadas
 * por el daemon. Al detenerse se descartan los trabajos pendientes y se espera
 * solo al que esté en curso.
 */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "platform/linux/linux_parts.h"

typedef struct {
    ms_job_fn run;
    ms_job_fn discard;
    void *job;
} queued_job;

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t ready;
    queued_job queue[MS_LINUX_EXECUTOR_CAPACITY];
    size_t head;
    size_t count;
    bool started;
    bool stopping;
    pthread_t thread;
} executor_state;

static executor_state executor; /* uno por proceso */

static void *worker(void *arg) {
    (void)arg;
    executor_state *ex = &executor;
    for (;;) {
        pthread_mutex_lock(&ex->lock);
        while (ex->count == 0 && !ex->stopping) {
            pthread_cond_wait(&ex->ready, &ex->lock);
        }
        if (ex->count == 0) { /* parada sin trabajos pendientes */
            pthread_mutex_unlock(&ex->lock);
            return NULL;
        }
        queued_job job = ex->queue[ex->head];
        ex->head = (ex->head + 1) % MS_LINUX_EXECUTOR_CAPACITY;
        ex->count--;
        pthread_mutex_unlock(&ex->lock);
        job.run(job.job);
    }
}

bool ms_executor_submit(ms_job_fn run, ms_job_fn discard, void *job) {
    executor_state *ex = &executor;
    pthread_mutex_lock(&ex->lock);
    bool accepted = !ex->stopping && ex->count < MS_LINUX_EXECUTOR_CAPACITY;
    if (accepted && !ex->started) {
        ex->started = pthread_create(&ex->thread, NULL, worker, ex) == 0;
        accepted = ex->started;
    }
    if (accepted) {
        size_t tail = (ex->head + ex->count) % MS_LINUX_EXECUTOR_CAPACITY;
        ex->queue[tail] = (queued_job){run, discard, job};
        ex->count++;
        pthread_cond_signal(&ex->ready);
    }
    pthread_mutex_unlock(&ex->lock);
    return accepted;
}


void ms_linux_executor_init(void) {
    memset(&executor, 0, sizeof executor);
    pthread_mutex_init(&executor.lock, NULL);
    pthread_cond_init(&executor.ready, NULL);
}

void ms_linux_executor_stop(void) {
    executor_state *ex = &executor;
    queued_job pending[MS_LINUX_EXECUTOR_CAPACITY];
    pthread_mutex_lock(&ex->lock);
    ex->stopping = true;
    size_t n = ex->count;
    for (size_t i = 0; i < n; i++) {
        pending[i] = ex->queue[(ex->head + i) % MS_LINUX_EXECUTOR_CAPACITY];
    }
    ex->count = 0;
    pthread_cond_broadcast(&ex->ready);
    pthread_mutex_unlock(&ex->lock);
    for (size_t i = 0; i < n; i++) {
        pending[i].discard(pending[i].job);
    }
    if (ex->started) {
        pthread_join(ex->thread, NULL);
        ex->started = false;
    }
    pthread_cond_destroy(&ex->ready);
    pthread_mutex_destroy(&ex->lock);
}
