#include "platform/linux/proc_reader.h"

#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "core/base/str.h"
#include "platform/linux/proc_parse.h"

#define STAT_BUF_SIZE 2048

/* ---- Lectura de archivos de /proc ---------------------------------------------- */

ssize_t ms_linux_read_at(int dir_fd, const char *path, char *buf, size_t size) {
    if (size == 0) {
        errno = EINVAL;
        return -1;
    }
    int fd = openat(dir_fd, path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return -1;
    }
    size_t total = 0;
    while (total < size - 1) {
        ssize_t got = read(fd, buf + total, size - 1 - total);
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got < 0) {
            int saved = errno;
            close(fd);
            errno = saved;
            return -1;
        }
        if (got == 0) {
            break;
        }
        total += (size_t)got;
    }
    close(fd);
    buf[total] = '\0';
    return (ssize_t)total;
}

/* ---- Caché de usuarios ------------------------------------------------------------ */

#define PW_BUF_SIZE 16384

static void resolve(uint32_t uid, char *out, size_t size) {
    struct passwd pw;
    struct passwd *found = NULL;
    char buf[PW_BUF_SIZE];
    if (getpwuid_r((uid_t)uid, &pw, buf, sizeof buf, &found) == 0 && found != NULL &&
        found->pw_name != NULL) {
        ms_strlcpy(out, found->pw_name, size);
    } else {
        snprintf(out, size, "%u", uid);
    }
}

static void user_lookup(ms_user_cache *cache, uint32_t uid, char *out, size_t size) {
    for (size_t i = 0; i < cache->count; i++) {
        if (cache->entries[i].uid == uid) {
            ms_strlcpy(out, cache->entries[i].name, size);
            return;
        }
    }
    if (cache->count == MS_USER_CACHE_MAX) {
        cache->count = 0;
    }
    ms_user_entry *entry = &cache->entries[cache->count++];
    entry->uid = uid;
    resolve(uid, entry->name, sizeof entry->name);
    ms_strlcpy(out, entry->name, size);
}

/* ---- Recorrido de /proc ---------------------------------------------------------- */

bool ms_proc_reader_open(ms_proc_reader *reader) {
    long hz = sysconf(_SC_CLK_TCK);
    long page = sysconf(_SC_PAGESIZE);
    reader->proc_dir = opendir("/proc");
    if (reader->proc_dir == NULL || hz <= 0 || page <= 0) {
        ms_proc_reader_close(reader);
        return false;
    }
    reader->clock_hz = (uint64_t)hz;
    reader->page_size = (uint64_t)page;
    reader->users.count = 0;
    return true;
}

void ms_proc_reader_close(ms_proc_reader *reader) {
    if (reader->proc_dir != NULL) {
        closedir(reader->proc_dir);
        reader->proc_dir = NULL;
    }
}

static bool parse_pid(const char *name, int32_t *pid) {
    uint64_t value;
    if (!ms_parse_u64(name, &value) || value == 0 || value > INT32_MAX) {
        return false;
    }
    *pid = (int32_t)value;
    return true;
}

static bool read_stat(ms_proc_reader *reader, int pid_fd, ms_proc_sample *out) {
    char buf[STAT_BUF_SIZE];
    ssize_t n = ms_linux_read_at(pid_fd, "stat", buf, sizeof buf);
    ms_linux_stat st;
    if (n <= 0 || !ms_linux_parse_stat(buf, (size_t)n, &st)) {
        return false;
    }
    ms_strlcpy(out->name, st.comm, sizeof out->name);
    out->cpu_time_ns = ms_linux_ticks_to_ns(st.utime_ticks + st.stime_ticks, reader->clock_hz);
    out->key.start_ns = ms_linux_ticks_to_ns(st.start_ticks, reader->clock_hz);
    out->rss_bytes = st.rss_pages * reader->page_size;
    return true;
}

static void read_cmdline(int pid_fd, ms_proc_sample *out) {
    char buf[MS_CMDLINE_MAX];
    ssize_t n = ms_linux_read_at(pid_fd, "cmdline", buf, sizeof buf);
    if (n > 0) {
        ms_linux_parse_cmdline(buf, (size_t)n, out->cmdline, sizeof out->cmdline, out->exe_name,
                               sizeof out->exe_name);
    }
    if (out->cmdline[0] == '\0') { /* hilo del kernel: se muestra "[nombre]" como hace ps */
        snprintf(out->cmdline, sizeof out->cmdline, "[%s]", out->name);
    }
}

static bool read_process(ms_proc_reader *reader, const char *dir_name, int32_t pid,
                         ms_proc_sample *out) {
    int pid_fd = openat(dirfd(reader->proc_dir), dir_name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (pid_fd < 0) {
        return false;
    }
    struct stat info;
    bool ok = fstat(pid_fd, &info) == 0 && read_stat(reader, pid_fd, out);
    if (ok) {
        out->key.pid = pid;
        read_cmdline(pid_fd, out);
        user_lookup(&reader->users, (uint32_t)info.st_uid, out->user, sizeof out->user);
    }
    close(pid_fd);
    return ok;
}

bool ms_proc_reader_read(ms_proc_reader *reader, ms_proc_list *out) {
    if (reader->proc_dir == NULL) {
        return false;
    }
    rewinddir(reader->proc_dir);
    struct dirent *entry;
    ms_proc_sample sample;
    while ((entry = readdir(reader->proc_dir)) != NULL) {
        int32_t pid;
        if (!parse_pid(entry->d_name, &pid)) {
            continue;
        }
        memset(&sample, 0, sizeof sample);
        if (!read_process(reader, entry->d_name, pid, &sample)) {
            continue; /* desapareció o no se puede leer: se omite */
        }
        ms_proc_sample *slot = ms_proc_list_push(out);
        if (slot == NULL) {
            return false;
        }
        *slot = sample;
    }
    return true;
}
