#include "apps/monitorsys/format.h"

#include <stdio.h>
#include <string.h>

#include "core/contract/types.h"
#include "core/monitoring/evaluator.h"
#include "core/monitoring/metric.h"

#define GIB (1024.0 * 1024.0 * 1024.0)
#define SECONDS_PER_HOUR 3600ULL

void ms_fmt_bytes(uint64_t bytes, char *buf, size_t size) {
    double mib = (double)bytes / (double)MS_BYTES_PER_MB;
    if (mib < 10000.0) {
        snprintf(buf, size, "%.1fM", mib);
    } else {
        snprintf(buf, size, "%.2fG", (double)bytes / GIB);
    }
}

void ms_fmt_cputime(uint64_t ns, char *buf, size_t size) {
    uint64_t total_cs = ns / (MS_NS_PER_SEC / 100);
    uint64_t seconds = total_cs / 100;
    if (seconds < SECONDS_PER_HOUR) {
        snprintf(buf, size, "%llu:%02llu.%02llu", (unsigned long long)(seconds / 60),
                 (unsigned long long)(seconds % 60), (unsigned long long)(total_cs % 100));
    } else {
        snprintf(buf, size, "%llu:%02llu:%02llu", (unsigned long long)(seconds / 3600),
                 (unsigned long long)(seconds % 3600 / 60), (unsigned long long)(seconds % 60));
    }
}

void ms_fmt_exceeding(uint8_t exceeding, uint8_t alerting, char *buf, size_t size) {
    static const char *const LABELS[MS_METRIC_COUNT] = {"CPU", "MEM", "TCPU"};
    size_t used = 0;
    if (size == 0) {
        return;
    }
    buf[0] = '\0';
    for (int m = 0; m < MS_METRIC_COUNT; m++) {
        if (!(exceeding & MS_METRIC_MASK(m))) {
            continue;
        }
        int n = snprintf(buf + used, size - used, "%s%s%s", used > 0 ? " " : "", LABELS[m],
                         (alerting & MS_METRIC_MASK(m)) ? "!" : "");
        if (n < 0 || (size_t)n >= size - used) {
            return;
        }
        used += (size_t)n;
    }
}

void ms_tui_sanitize(const char *src, char *dst, size_t size) {
    if (size == 0) {
        return;
    }
    size_t i = 0;
    for (; src[i] != '\0' && i + 1 < size; i++) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c < 0x20 || c == 0x7f) ? '?' : (char)c;
    }
    if (src[i] != '\0') { /* truncado: no dejar una secuencia UTF-8 a medias */
        while (i > 0 && ((unsigned char)dst[i - 1] & 0xC0) == 0x80) {
            i--;
        }
        if (i > 0 && ((unsigned char)dst[i - 1] & 0xC0) == 0xC0) {
            i--;
        }
    }
    dst[i] = '\0';
}

size_t ms_utf8_fit(const char *text, size_t max_cols, size_t *cols) {
    size_t bytes = 0;
    size_t used = 0;
    while (text[bytes] != '\0') {
        size_t next = bytes + 1;
        while (((unsigned char)text[next] & 0xC0) == 0x80) {
            next++; /* bytes de continuación del mismo carácter */
        }
        if (used == max_cols) {
            break;
        }
        used++;
        bytes = next;
    }
    *cols = used;
    return bytes;
}
