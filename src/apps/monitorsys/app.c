#include "apps/monitorsys/app.h"

#include <stdio.h>
#include <string.h>

#include "apps/monitorsys/keys.h"
#include "apps/monitorsys/render.h"
#include "apps/monitorsys/tui_state.h"
#include "core/base/args.h"
#include "core/base/str.h"
#include "core/config/config_parse.h"
#include "core/config/config_paths.h"
#include "core/contract/platform.h"
#include "core/engine/monitor.h"

#define FIRST_SAMPLE_DELAY_NS (MS_NS_PER_SEC / 2) /* primera medida de CPU rápida */
#define NS_PER_MS 1000000ULL

typedef struct {
    const ms_screen *screen;
    const ms_tui_options *opts;
    ms_config cfg;
    ms_monitor *monitor;
    ms_tui_state st;
} tui_app;

/* Lee los umbrales; si no se puede, sigue sin umbrales y lo explica. */
static void load_config(tui_app *app) {
    ms_error err = {0};
    ms_config_free(&app->cfg);
    if (ms_config_load(app->st.conf_path, &app->cfg, &err)) {
        snprintf(app->st.message, sizeof app->st.message, "Umbrales leídos de %s",
                 app->st.conf_path);
    } else {
        snprintf(app->st.message, sizeof app->st.message, "Sin umbrales: %s", err.msg);
    }
    app->st.interval_sec =
        app->opts->interval_sec > 0 ? app->opts->interval_sec : app->cfg.interval_sec;
}

static void refresh_data(tui_app *app) {
    ms_error err = {0};
    if (!ms_monitor_tick(app->monitor, &app->cfg, &err)) {
        snprintf(app->st.message, sizeof app->st.message, "Error al leer los procesos: %s",
                 err.msg);
        return;
    }
    const ms_proc_stat *stats;
    const ms_eval_status *status;
    size_t count = ms_monitor_processes(app->monitor, &stats, &status);
    ms_tui_model_load(&app->st.model, stats, status, count, ms_monitor_system(app->monitor));
    app->st.wall_time_s = ms_clock_wall_s();
}

static bool init(tui_app *app, ms_error *err) {
    ms_config_paths paths;
    if (!ms_config_paths_resolve(app->opts->config_dir, &paths, err)) {
        return false;
    }
    ms_strlcpy(app->st.conf_path, paths.conf, sizeof app->st.conf_path);
    if (!ms_env_hostname(app->st.host, sizeof app->st.host)) {
        ms_strlcpy(app->st.host, "desconocido", sizeof app->st.host);
    }
    ms_tui_model_init(&app->st.model);
    ms_config_init(&app->cfg);
    load_config(app);
    app->monitor = ms_monitor_create(NULL); /* sin canales: la TUI solo muestra */
    if (app->monitor == NULL) {
        ms_error_set(err, 0, "memoria insuficiente");
        return false;
    }
    return true;
}

static int timeout_ms(uint64_t next_tick) {
    uint64_t now = ms_clock_now_ns();
    return next_tick > now ? (int)((next_tick - now + NS_PER_MS - 1) / NS_PER_MS) : 0;
}

static void run_loop(tui_app *app) {
    refresh_data(app);
    uint64_t next_tick = ms_clock_now_ns() + FIRST_SAMPLE_DELAY_NS;
    for (;;) {
        ms_tui_render(app->screen, &app->st);
        int key = app->screen->read_key(app->screen->ctx, timeout_ms(next_tick));
        if (key == MS_KEY_NONE) {
            if (ms_clock_now_ns() >= next_tick) {
                refresh_data(app);
                next_tick = ms_clock_now_ns() + (uint64_t)app->st.interval_sec * MS_NS_PER_SEC;
            }
            continue;
        }
        ms_tui_action action = ms_tui_handle_key(&app->st, key);
        if (action == MS_TUI_QUIT) {
            return;
        }
        if (action == MS_TUI_RELOAD) {
            load_config(app);
        }
    }
}

int ms_tui_run(const ms_screen *screen, const ms_tui_options *opts,
               ms_error *err) {
    tui_app app;
    memset(&app, 0, sizeof app);
    app.screen = screen;
    app.opts = opts;
    int rc = 0;
    if (init(&app, err)) {
        run_loop(&app);
    } else {
        rc = 1;
    }
    ms_monitor_destroy(app.monitor);
    ms_tui_model_free(&app.st.model);
    ms_config_free(&app.cfg);
    return rc;
}

/* ---- Opciones de línea de órdenes ---- */

#define MAX_INTERVAL_SEC 3600

static const char USAGE[] =
    "Uso: monitorsys [opciones]\n"
    "\n"
    "Monitor de procesos en la terminal. Resalta los procesos que superan los umbrales\n"
    "de monitorsys.conf. No necesita privilegios de administrador.\n"
    "\n"
    "  -c, --config-dir DIR   directorio de monitorsys.conf\n"
    "  -i, --interval SEG     intervalo de refresco (por defecto, el de la configuración)\n"
    "  -h, --help             muestra esta ayuda\n"
    "  -V, --version          muestra la versión\n"
    "\n"
    "Las teclas de la interfaz se muestran en su barra inferior.\n";

const char *ms_tui_usage(void) {
    return USAGE;
}

ms_tui_opt ms_tui_parse_args(int argc, char **argv, ms_tui_options *out, ms_error *err) {
    out->config_dir = NULL;
    out->interval_sec = 0;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (ms_arg_is(arg, "-h", "--help")) {
            return MS_TUI_OPT_HELP;
        }
        if (ms_arg_is(arg, "-V", "--version")) {
            return MS_TUI_OPT_VERSION;
        }
        const char *value = NULL;
        uint64_t seconds = 0;
        if (ms_arg_is(arg, "-c", "--config-dir")) {
            if ((out->config_dir = ms_arg_value(argc, argv, &i, err)) == NULL) {
                return MS_TUI_OPT_ERROR;
            }
        } else if (ms_arg_is(arg, "-i", "--interval")) {
            if ((value = ms_arg_value(argc, argv, &i, err)) == NULL) {
                return MS_TUI_OPT_ERROR;
            }
            if (!ms_parse_u64(value, &seconds) || seconds == 0 || seconds > MAX_INTERVAL_SEC) {
                ms_error_set(err, 0, "'%s': el intervalo debe ser un entero entre 1 y %d",
                             value, MAX_INTERVAL_SEC);
                return MS_TUI_OPT_ERROR;
            }
            out->interval_sec = (uint32_t)seconds;
        } else {
            ms_error_set(err, 0, "opción desconocida '%s'", arg);
            return MS_TUI_OPT_ERROR;
        }
    }
    return MS_TUI_OPT_RUN;
}
