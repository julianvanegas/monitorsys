#include "core/base/error.h"

#include <stdarg.h>
#include <stdio.h>

void ms_error_set(ms_error *err, int line, const char *fmt, ...) {
    if (err == NULL) {
        return;
    }
    err->line = line;
    int prefix = 0;
    if (line > 0) {
        prefix = snprintf(err->msg, sizeof err->msg, "línea %d: ", line);
        if (prefix < 0 || (size_t)prefix >= sizeof err->msg) {
            prefix = 0;
        }
    }
    va_list args;
    va_start(args, fmt);
    vsnprintf(err->msg + prefix, sizeof err->msg - (size_t)prefix, fmt, args);
    va_end(args);
}

void ms_error_at_line(ms_error *err, int line) {
    if (err == NULL || err->line > 0 || line <= 0) {
        return;
    }
    char original[MS_ERROR_MSG_MAX];
    snprintf(original, sizeof original, "%s", err->msg);
    ms_error_set(err, line, "%s", original);
}
