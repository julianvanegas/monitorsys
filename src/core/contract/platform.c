/* Partes del contrato que no dependen del sistema operativo. */
#include "core/contract/platform.h"

#include <stdarg.h>
#include <stdio.h>

#define MS_LOG_MSG_MAX 2048

void ms_logf(ms_log_level level, const char *fmt, ...) {
    char message[MS_LOG_MSG_MAX];
    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof message, fmt, args);
    va_end(args);
    ms_log_write(level, message);
}
