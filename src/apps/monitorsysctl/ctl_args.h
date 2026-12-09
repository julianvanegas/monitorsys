/* Línea de órdenes de monitorsysctl (C estándar, sin getopt). */
#ifndef MS_CTL_ARGS_H
#define MS_CTL_ARGS_H

#include <stdbool.h>

#include "core/base/error.h"

typedef enum {
    MS_CTL_HELP,
    MS_CTL_VERSION,
    MS_CTL_SHOW,
    MS_CTL_SET,
    MS_CTL_SMTP_SET,
    MS_CTL_TEST_EMAIL,
} ms_ctl_command;

typedef struct {
    ms_ctl_command command;
    const char *config_dir; /* NULL: el de la plataforma */
    const char *pid_file;   /* NULL: el de la plataforma */
    const char *key;        /* set */
    const char *value;      /* set */
} ms_ctl_args;

bool ms_ctl_parse_args(int argc, char **argv, ms_ctl_args *out, ms_error *err);

const char *ms_ctl_usage(void);

#endif
