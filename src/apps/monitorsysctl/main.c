/* Punto de entrada de monitorsysctl. */
#include <stdio.h>

#include "adapters/smtp_curl/transport_factory.h"
#include "apps/monitorsysctl/ctl.h"
#include "apps/monitorsysctl/ctl_args.h"
#include "core/contract/platform.h"

int main(int argc, char **argv) {
    ms_ctl_args args;
    ms_error err = {0};
    if (!ms_ctl_parse_args(argc, argv, &args, &err)) {
        fprintf(stderr, "monitorsysctl: %s\n\n%s", err.msg, ms_ctl_usage());
        return MS_CTL_EXIT_USAGE;
    }
    if (args.command == MS_CTL_HELP) {
        fputs(ms_ctl_usage(), stdout);
        return MS_CTL_EXIT_OK;
    }
    if (args.command == MS_CTL_VERSION) {
        printf("monitorsysctl %s\n", MS_VERSION);
        return MS_CTL_EXIT_OK;
    }
    ms_mail_transport transport;
    if (!ms_mail_transport_open(&transport, &err)) {
        fprintf(stderr, "monitorsysctl: %s\n", err.msg);
        return MS_CTL_EXIT_ERROR;
    }
    if (!ms_platform_init()) {
        fprintf(stderr, "monitorsysctl: no se pudo inicializar la plataforma\n");
        ms_mail_transport_close(&transport);
        return MS_CTL_EXIT_ERROR;
    }
    int rc = ms_ctl_run(&transport, &args, stdout, stderr);
    ms_platform_shutdown();
    ms_mail_transport_close(&transport);
    return rc;
}
