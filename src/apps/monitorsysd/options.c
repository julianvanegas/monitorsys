#include "apps/monitorsysd/options.h"

#include <stddef.h>

#include "core/base/args.h"

static const char USAGE[] =
    "Uso: monitorsysd [opciones]\n"
    "\n"
    "Daemon de monitorsys: vigila los procesos y avisa cuando superan los umbrales.\n"
    "\n"
    "  -c, --config-dir DIR   directorio de monitorsys.conf y smtp.conf\n"
    "  -p, --pid-file RUTA    archivo de PID\n"
    "  -h, --help             muestra esta ayuda\n"
    "  -V, --version          muestra la versión\n"
    "\n"
    "Señales: SIGHUP recarga la configuración; SIGTERM o SIGINT termina.\n";

const char *ms_daemon_usage(void) {
    return USAGE;
}

ms_daemon_opt_result ms_daemon_parse_args(int argc, char **argv, ms_daemon_options *out,
                                          ms_error *err) {
    out->config_dir = NULL;
    out->pid_file = NULL;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (ms_arg_is(arg, "-h", "--help")) {
            return MS_DAEMON_OPT_HELP;
        }
        if (ms_arg_is(arg, "-V", "--version")) {
            return MS_DAEMON_OPT_VERSION;
        }
        const char **target = ms_arg_is(arg, "-c", "--config-dir") ? &out->config_dir
                              : ms_arg_is(arg, "-p", "--pid-file") ? &out->pid_file
                                                             : NULL;
        if (target == NULL) {
            ms_error_set(err, 0, "opción desconocida '%s'", arg);
            return MS_DAEMON_OPT_ERROR;
        }
        if ((*target = ms_arg_value(argc, argv, &i, err)) == NULL) {
            return MS_DAEMON_OPT_ERROR;
        }
    }
    return MS_DAEMON_OPT_RUN;
}
