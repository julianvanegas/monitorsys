/* Informe de errores legibles (los mensajes están en español, para el administrador). */
#ifndef MS_CORE_ERROR_H
#define MS_CORE_ERROR_H

#include "core/base/compiler.h"

#define MS_ERROR_MSG_MAX 256

typedef struct {
    int line; /* línea (desde 1) de la entrada errónea; 0 si no aplica */
    char msg[MS_ERROR_MSG_MAX];
} ms_error;

/* Rellena err (si no es NULL). Si line > 0, antepone "línea N: " al mensaje. */
void ms_error_set(ms_error *err, int line, const char *fmt, ...) MS_PRINTF(3, 4);

/* Añade "línea N: " a un error ya rellenado que aún no indica la línea. */
void ms_error_at_line(ms_error *err, int line);

#endif
