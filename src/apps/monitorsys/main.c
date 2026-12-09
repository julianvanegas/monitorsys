/* Punto de entrada de monitorsys, la interfaz de terminal. */
#include <stdio.h>

#include "adapters/curses/curses_screen.h"
#include "apps/monitorsys/app.h"
#include "core/contract/platform.h"

#define EXIT_USAGE 2

int main(int argc, char **argv) {
    ms_tui_options opts;
    ms_error err = {0};
    switch (ms_tui_parse_args(argc, argv, &opts, &err)) {
    case MS_TUI_OPT_HELP:
        fputs(ms_tui_usage(), stdout);
        return 0;
    case MS_TUI_OPT_VERSION:
        printf("monitorsys %s\n", MS_VERSION);
        return 0;
    case MS_TUI_OPT_ERROR:
        fprintf(stderr, "monitorsys: %s\n\n%s", err.msg, ms_tui_usage());
        return EXIT_USAGE;
    case MS_TUI_OPT_RUN:
    default:
        break;
    }
    if (!ms_platform_init()) {
        fprintf(stderr, "monitorsys: no se pudo inicializar la plataforma\n");
        return 1;
    }
    ms_screen screen;
    if (!ms_curses_screen_open(&screen)) {
        fprintf(stderr, "monitorsys: no se pudo iniciar la terminal\n");
        ms_platform_shutdown();
        return 1;
    }
    int rc = ms_tui_run(&screen, &opts, &err);
    ms_curses_screen_close(&screen);
    if (rc != 0) {
        fprintf(stderr, "monitorsys: %s\n", err.msg);
    }
    ms_platform_shutdown();
    return rc;
}
