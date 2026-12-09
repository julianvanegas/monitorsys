/*
 * Ejecutor y terminal de la plataforma fake. Los trabajos no corren solos: el
 * test decide cuándo con ms_fake_run_jobs, lo que permite comprobar que el
 * canal de correo no bloquea. La terminal devuelve líneas preparadas de antemano.
 */
#include "platform/fake/fake_internal.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"
#include "core/base/str.h"


bool ms_executor_submit(ms_job_fn run, ms_job_fn discard, void *job) {
    ms_fake *fake = ms_fake_current();
    if (fake->job_count >= fake->job_capacity) {
        return false;
    }
    void *jobs = ms_buf_grow(fake->jobs, &fake->job_cap, fake->job_count + 1, sizeof *fake->jobs);
    if (jobs == NULL) {
        return false;
    }
    fake->jobs = jobs;
    fake->jobs[fake->job_count++] = (fake_job){run, discard, job};
    return true;
}

bool ms_terminal_read_line(const char *prompt, bool echo, char *buf, size_t size) {
    ms_fake *fake = ms_fake_current();
    (void)prompt;
    fake->prompt_count++;
    fake->hidden_prompt_count += !echo;
    if (fake->input_next >= fake->input_count) {
        return false;
    }
    ms_strlcpy(buf, fake->inputs[fake->input_next++], size);
    return true;
}


void ms_fake_free_executor(ms_fake *fake) {
    for (size_t i = 0; i < fake->job_count; i++) {
        fake->jobs[i].discard(fake->jobs[i].job);
    }
    free(fake->jobs);
    for (size_t i = 0; i < fake->input_count; i++) {
        free(fake->inputs[i]);
    }
    free(fake->inputs);
}

size_t ms_fake_run_jobs(ms_fake *fake) {
    size_t ran = 0;
    while (fake->job_count > 0) {
        fake_job job = fake->jobs[0];
        memmove(fake->jobs, fake->jobs + 1, --fake->job_count * sizeof *fake->jobs);
        job.run(job.job);
        ran++;
    }
    return ran;
}

size_t ms_fake_pending_jobs(const ms_fake *fake) {
    return fake->job_count;
}

void ms_fake_set_executor_capacity(ms_fake *fake, size_t capacity) {
    fake->job_capacity = capacity;
}

bool ms_fake_add_input(ms_fake *fake, const char *line) {
    void *inputs =
        ms_buf_grow(fake->inputs, &fake->input_cap, fake->input_count + 1, sizeof *fake->inputs);
    if (inputs == NULL) {
        return false;
    }
    fake->inputs = inputs;
    size_t len = strlen(line) + 1;
    char *copy = malloc(len);
    if (copy == NULL) {
        return false;
    }
    memcpy(copy, line, len);
    fake->inputs[fake->input_count++] = copy;
    return true;
}

size_t ms_fake_hidden_prompts(const ms_fake *fake) {
    return fake->hidden_prompt_count;
}
