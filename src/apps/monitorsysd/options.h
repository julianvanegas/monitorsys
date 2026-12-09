/* Opciones de línea de órdenes de monitorsysd (C estándar, sin getopt). */
#ifndef MS_DAEMON_OPTIONS_H
#define MS_DAEMON_OPTIONS_H

#include "core/base/error.h"

typedef struct {
    const char *config_dir; /* NULL: el directorio de la plataforma */
    const char *pid_file;   /* NULL: el archivo de PID de la plataforma */
} ms_daemon_options;

typedef enum {
    MS_DAEMON_OPT_RUN,
    MS_DAEMON_OPT_HELP,
    MS_DAEMON_OPT_VERSION,
    MS_DAEMON_OPT_ERROR,
} ms_daemon_opt_result;

ms_daemon_opt_result ms_daemon_parse_args(int argc, char **argv, ms_daemon_options *out,
                                          ms_error *err);

const char *ms_daemon_usage(void);

#endif
