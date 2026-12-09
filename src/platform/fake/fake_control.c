/* API de control de la plataforma fake, que usan los tests para montar escenarios. */
#include "platform/fake/fake_internal.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"
#include "core/base/str.h"

#define FAKE_CPU_COUNT 4
#define FAKE_MEM_TOTAL (8ULL * 1024 * MS_BYTES_PER_MB)

static ms_fake *current;    /* sobre el que actúa el contrato */
static ms_fake *owned_by_init; /* el que creó ms_platform_init, si fue así */

ms_fake *ms_fake_current(void) {
    return current;
}

/* Un binario enlazado con fake (compilación sin SO) también puede arrancar. */
bool ms_platform_init(void) {
    if (current == NULL) {
        owned_by_init = ms_fake_create();
    }
    return current != NULL;
}

void ms_platform_shutdown(void) {
    ms_fake_destroy(owned_by_init);
    owned_by_init = NULL;
}

ms_fake *ms_fake_create(void) {
    ms_fake *fake = calloc(1, sizeof *fake);
    if (fake == NULL) {
        return NULL;
    }
    fake->now_ns = MS_FAKE_START_NS;
    fake->system.cpu_count = FAKE_CPU_COUNT;
    fake->system.mem_total_bytes = FAKE_MEM_TOTAL;
    fake->system.mem_free_bytes = FAKE_MEM_TOTAL / 2;
    fake->job_capacity = MS_FAKE_DEFAULT_JOB_CAPACITY;
    current = fake;
    return fake;
}

void ms_fake_destroy(ms_fake *fake) {
    if (fake == NULL) {
        return;
    }
    if (current == fake) {
        current = NULL;
    }
    free(fake->procs);
    free(fake->logs);
    ms_fake_free_files(fake);
    ms_fake_free_events(fake);
    ms_fake_free_executor(fake);
    free(fake);
}


void ms_fake_advance(ms_fake *fake, uint64_t ns) {
    for (size_t i = 0; i < fake->proc_count; i++) {
        fake_proc *proc = &fake->procs[i];
        proc->sample.cpu_time_ns += (uint64_t)((double)ns * proc->cpu_load_pct / 100.0);
    }
    fake->now_ns += ns;
}

uint64_t ms_fake_now(const ms_fake *fake) {
    return fake->now_ns;
}

static fake_proc *find_proc(ms_fake *fake, int32_t pid) {
    for (size_t i = 0; i < fake->proc_count; i++) {
        if (fake->procs[i].sample.key.pid == pid) {
            return &fake->procs[i];
        }
    }
    return NULL;
}

bool ms_fake_spawn(ms_fake *fake, int32_t pid, const char *user, const char *name) {
    if (find_proc(fake, pid) != NULL) {
        return false;
    }
    void *procs =
        ms_buf_grow(fake->procs, &fake->proc_cap, fake->proc_count + 1, sizeof *fake->procs);
    if (procs == NULL) {
        return false;
    }
    fake->procs = procs;
    fake_proc *proc = &fake->procs[fake->proc_count++];
    memset(proc, 0, sizeof *proc);
    proc->sample.key.pid = pid;
    proc->sample.key.start_ns = fake->now_ns;
    ms_strlcpy(proc->sample.user, user, sizeof proc->sample.user);
    ms_strlcpy(proc->sample.name, name, sizeof proc->sample.name);
    ms_strlcpy(proc->sample.exe_name, name, sizeof proc->sample.exe_name);
    ms_strlcpy(proc->sample.cmdline, name, sizeof proc->sample.cmdline);
    return true;
}

bool ms_fake_kill(ms_fake *fake, int32_t pid) {
    fake_proc *proc = find_proc(fake, pid);
    if (proc == NULL) {
        return false;
    }
    fake_proc *last = &fake->procs[--fake->proc_count];
    if (proc != last) {
        *proc = *last;
    }
    return true;
}

ms_proc_sample *ms_fake_find(ms_fake *fake, int32_t pid) {
    fake_proc *proc = find_proc(fake, pid);
    return proc != NULL ? &proc->sample : NULL;
}

bool ms_fake_set_cpu_load(ms_fake *fake, int32_t pid, double cpu_pct) {
    fake_proc *proc = find_proc(fake, pid);
    if (proc == NULL) {
        return false;
    }
    proc->cpu_load_pct = cpu_pct;
    return true;
}

bool ms_fake_set_rss(ms_fake *fake, int32_t pid, uint64_t bytes) {
    fake_proc *proc = find_proc(fake, pid);
    if (proc == NULL) {
        return false;
    }
    proc->sample.rss_bytes = bytes;
    return true;
}

size_t ms_fake_process_count(const ms_fake *fake) {
    return fake->proc_count;
}

void ms_fake_set_admin(ms_fake *fake, bool admin) {
    fake->admin = admin;
}

void ms_fake_fail_reads(ms_fake *fake, bool fail) {
    fake->fail_reads = fail;
}

size_t ms_fake_log_count(const ms_fake *fake) {
    return fake->log_count;
}

const char *ms_fake_log_message(const ms_fake *fake, size_t index, ms_log_level *level) {
    if (index >= fake->log_count) {
        return NULL;
    }
    if (level != NULL) {
        *level = fake->logs[index].level;
    }
    return fake->logs[index].message;
}
