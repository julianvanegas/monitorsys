/*
 * Bucle de la TUI: refresca los datos en cada intervalo con el mismo motor que
 * el daemon (sin canales de notificación) y atiende las teclas en cuanto llegan,
 * así que la respuesta no espera al siguiente refresco. Solo lee la
 * configuración: funciona con un usuario sin privilegios.
 */
#ifndef MS_TUI_APP_H
#define MS_TUI_APP_H

#include <stdint.h>

#include "apps/monitorsys/screen.h"
#include "core/base/error.h"
#include "core/contract/platform.h"

typedef struct {
    const char *config_dir; /* NULL: el de la plataforma */
    uint32_t interval_sec;  /* 0: el de monitorsys.conf */
} ms_tui_options;

typedef enum { MS_TUI_OPT_RUN, MS_TUI_OPT_HELP, MS_TUI_OPT_VERSION, MS_TUI_OPT_ERROR } ms_tui_opt;

/* Opciones de línea de órdenes de monitorsys. */
ms_tui_opt ms_tui_parse_args(int argc, char **argv, ms_tui_options *out, ms_error *err);
const char *ms_tui_usage(void);

/* Ejecuta la TUI hasta que el usuario sale. Devuelve 0, o 1 con err si falla. */
/* La plataforma ya debe estar iniciada. */
int ms_tui_run(const ms_screen *screen, const ms_tui_options *opts,
               ms_error *err);

#endif
