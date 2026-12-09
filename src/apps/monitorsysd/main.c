/* Punto de entrada de monitorsysd. */
#include <stdio.h>

#include "adapters/smtp_curl/transport_factory.h"
#include "apps/monitorsysd/daemon.h"
#include "apps/monitorsysd/options.h"
#include "core/contract/platform.h"

#define EXIT_USAGE 2

int main(int argc, char **argv) {
    ms_daemon_options opts;
    ms_error err = {0};
    switch (ms_daemon_parse_args(argc, argv, &opts, &err)) {
    case MS_DAEMON_OPT_HELP:
        fputs(ms_daemon_usage(), stdout);
        return 0;
    case MS_DAEMON_OPT_VERSION:
        printf("monitorsysd %s\n", MS_VERSION);
        return 0;
    case MS_DAEMON_OPT_ERROR:
        fprintf(stderr, "monitorsysd: %s\n\n%s", err.msg, ms_daemon_usage());
        return EXIT_USAGE;
    case MS_DAEMON_OPT_RUN:
    default:
        break;
    }
    ms_mail_transport transport;
    if (!ms_mail_transport_open(&transport, &err)) {
        fprintf(stderr, "monitorsysd: %s\n", err.msg);
        return MS_DAEMON_EXIT_FAILURE;
    }
    if (!ms_platform_init()) {
        fprintf(stderr, "monitorsysd: no se pudo inicializar la plataforma\n");
        ms_mail_transport_close(&transport);
        return MS_DAEMON_EXIT_FAILURE;
    }
    int rc = ms_daemon_run(&transport, &opts, &err);
    if (rc != MS_DAEMON_EXIT_OK) {
        fprintf(stderr, "monitorsysd: %s\n", err.msg);
    }
    /* La plataforma primero: su ejecutor espera al correo en curso, que usa el transporte. */
    ms_platform_shutdown();
    ms_mail_transport_close(&transport);
    return rc;
}
