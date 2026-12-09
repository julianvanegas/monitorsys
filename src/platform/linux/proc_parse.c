#include "platform/linux/proc_parse.h"

#include <string.h>

#include "core/base/str.h"

/* Posición de cada token tras el ')' de cierre de /proc/<pid>/stat (campo 3 = 0). */
enum {
    TOK_UTIME = 11,     /* campo 14 */
    TOK_STIME = 12,     /* campo 15 */
    TOK_STARTTIME = 19, /* campo 22 */
    TOK_RSS = 21,       /* campo 24 */
};

static const char *last_char(const char *buf, size_t len, char c) {
    for (size_t i = len; i > 0; i--) {
        if (buf[i - 1] == c) {
            return &buf[i - 1];
        }
    }
    return NULL;
}

static uint64_t *field_target(ms_linux_stat *out, int token) {
    switch (token) {
    case TOK_UTIME:
        return &out->utime_ticks;
    case TOK_STIME:
        return &out->stime_ticks;
    case TOK_STARTTIME:
        return &out->start_ticks;
    case TOK_RSS:
        return &out->rss_pages;
    default:
        return NULL;
    }
}

static bool parse_fields(const char *p, const char *end, ms_linux_stat *out) {
    int token = 0;
    int found = 0;
    while (p < end && token <= TOK_RSS) {
        while (p < end && ms_is_space(*p)) {
            p++;
        }
        const char *start = p;
        while (p < end && !ms_is_space(*p)) {
            p++;
        }
        if (start == p) {
            break;
        }
        uint64_t *target = field_target(out, token);
        if (target != NULL) {
            if (!ms_parse_u64_n(start, (size_t)(p - start), target)) {
                return false;
            }
            found++;
        }
        token++;
    }
    return found == 4;
}

bool ms_linux_parse_stat(const char *buf, size_t len, ms_linux_stat *out) {
    const char *open = memchr(buf, '(', len);
    const char *close = last_char(buf, len, ')');
    if (open == NULL || close == NULL || close < open) {
        return false;
    }
    memset(out, 0, sizeof *out);
    ms_strlcpy_n(out->comm, sizeof out->comm, open + 1, (size_t)(close - open - 1));
    return parse_fields(close + 1, buf + len, out);
}

void ms_linux_parse_cmdline(const char *buf, size_t len, char *cmdline, size_t cmdline_size,
                            char *exe, size_t exe_size) {
    while (len > 0 && buf[len - 1] == '\0') {
        len--;
    }
    size_t argv0_len = 0;
    while (argv0_len < len && buf[argv0_len] != '\0') {
        argv0_len++;
    }
    const char *slash = last_char(buf, argv0_len, '/');
    const char *base = slash != NULL ? slash + 1 : buf;
    ms_strlcpy_n(exe, exe_size, base, (size_t)(buf + argv0_len - base));

    ms_strlcpy_n(cmdline, cmdline_size, buf, len);
    size_t written = len < cmdline_size ? len : (cmdline_size > 0 ? cmdline_size - 1 : 0);
    for (size_t i = 0; i < written; i++) {
        if (cmdline[i] == '\0') {
            cmdline[i] = ' ';
        }
    }
}

/* Busca "Clave:   <n> kB" en meminfo y devuelve n * 1024. */
static bool meminfo_value(const char *buf, const char *key, uint64_t *bytes) {
    size_t key_len = strlen(key);
    for (const char *line = buf; line != NULL && *line != '\0';) {
        const char *next = strchr(line, '\n');
        if (strncmp(line, key, key_len) == 0 && line[key_len] == ':') {
            const char *p = line + key_len + 1;
            while (*p == ' ' || *p == '\t') {
                p++;
            }
            const char *digits = p;
            while (*p >= '0' && *p <= '9') {
                p++;
            }
            uint64_t kb;
            if (!ms_parse_u64_n(digits, (size_t)(p - digits), &kb) || kb > UINT64_MAX / 1024) {
                return false;
            }
            *bytes = kb * 1024;
            return true;
        }
        line = next != NULL ? next + 1 : NULL;
    }
    return false;
}

bool ms_linux_parse_meminfo(const char *buf, uint64_t *total, uint64_t *available) {
    if (!meminfo_value(buf, "MemTotal", total)) {
        return false;
    }
    return meminfo_value(buf, "MemAvailable", available) ||
           meminfo_value(buf, "MemFree", available);
}

bool ms_linux_parse_loadavg(const char *buf, double load[3]) {
    const char *p = buf;
    for (int i = 0; i < 3; i++) {
        while (*p == ' ') {
            p++;
        }
        char token[32];
        size_t n = 0;
        while (p[n] != '\0' && p[n] != ' ' && p[n] != '\n') {
            n++;
        }
        if (n == 0 || n >= sizeof token) {
            return false;
        }
        memcpy(token, p, n);
        token[n] = '\0';
        if (!ms_parse_decimal(token, &load[i])) {
            return false;
        }
        p += n;
    }
    return true;
}

uint64_t ms_linux_ticks_to_ns(uint64_t ticks, uint64_t hz) {
    if (hz == 0) {
        return 0;
    }
    return ticks / hz * MS_NS_PER_SEC + ticks % hz * MS_NS_PER_SEC / hz;
}
