#include "apps/monitorsysctl/ctl.h"

#include <string.h>

#include "core/contract/platform.h"

void ms_ctl_notify_daemon(ms_ctl *ctl) {
    ms_error err = {0};
    if (ms_service_request_reload(ctl->pid_path, &err)) {
        fprintf(ctl->out, "Se pidió al daemon que recargue la configuración.\n");
    } else {
        fprintf(ctl->err, "aviso: %s; el cambio se aplicará cuando arranque el daemon.\n",
                err.msg);
    }
}

static int dispatch(ms_ctl *ctl, const ms_ctl_args *args) {
    switch (args->command) {
    case MS_CTL_SHOW:
        return ms_ctl_show(ctl);
    case MS_CTL_SET:
        return ms_ctl_edit(ctl, args);
    case MS_CTL_SMTP_SET:
        return ms_ctl_smtp_set(ctl);
    case MS_CTL_TEST_EMAIL:
        return ms_ctl_test_email(ctl);
    case MS_CTL_HELP:
    case MS_CTL_VERSION:
    default:
        return MS_CTL_EXIT_USAGE;
    }
}

int ms_ctl_run(const ms_mail_transport *transport, const ms_ctl_args *args, FILE *out,
               FILE *err) {
    ms_ctl ctl;
    memset(&ctl, 0, sizeof ctl);
    ctl.transport = transport;
    ctl.out = out;
    ctl.err = err;
    if (!ms_env_is_admin()) {
        fprintf(err, "monitorsysctl: solo el administrador puede ejecutar esta orden "
                     "(prueba con sudo)\n");
        return MS_CTL_EXIT_ERROR;
    }
    ms_error perr = {0};
    if (!ms_config_paths_resolve(args->config_dir, &ctl.paths, &perr)) {
        fprintf(err, "monitorsysctl: %s\n", perr.msg);
        return MS_CTL_EXIT_ERROR;
    }
    ctl.pid_path = args->pid_file != NULL ? args->pid_file : ms_env_pid_file();
    return dispatch(&ctl, args);
}
