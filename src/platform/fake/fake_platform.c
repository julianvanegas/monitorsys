/* Implementación de las interfaces de plataforma sobre el estado del fake. */
#include "platform/fake/fake_internal.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"
#include "core/base/str.h"

bool ms_proc_read_all(ms_proc_list *out) {
    ms_fake *fake = ms_fake_current();
    if (fake->fail_reads) {
        return false;
    }
    for (size_t i = 0; i < fake->proc_count; i++) {
        ms_proc_sample *slot = ms_proc_list_push(out);
        if (slot == NULL) {
            return false;
        }
        *slot = fake->procs[i].sample;
    }
    return true;
}

bool ms_sys_read_totals(ms_sys_totals *out) {
    ms_fake *fake = ms_fake_current();
    *out = fake->system;
    return !fake->fail_reads;
}

uint64_t ms_clock_now_ns(void) {
    return ms_fake_current()->now_ns;
}

int64_t ms_clock_wall_s(void) {
    return MS_FAKE_WALL_BASE_S + (int64_t)(ms_fake_current()->now_ns / MS_NS_PER_SEC);
}

void ms_log_write(ms_log_level level, const char *message) {
    ms_fake *fake = ms_fake_current();
    void *logs = ms_buf_grow(fake->logs, &fake->log_cap, fake->log_count + 1, sizeof *fake->logs);
    if (logs == NULL) {
        return;
    }
    fake->logs = logs;
    fake_log *entry = &fake->logs[fake->log_count++];
    entry->level = level;
    ms_strlcpy(entry->message, message, sizeof entry->message);
}

bool ms_env_hostname(char *buf, size_t size) {
    ms_strlcpy(buf, "fake-host", size);
    return true;
}

bool ms_env_is_admin(void) {
    return ms_fake_current()->admin;
}

const char *ms_env_config_dir(void) {
    return "./fake-etc";
}

const char *ms_env_pid_file(void) {
    return "./fake-run/monitorsys.pid";
}

