#include "apps/monitorsysd/daemon.h"

#include <string.h>

#include "apps/monitorsysd/email_setup.h"
#include "core/alerting/notifier.h"
#include "core/channels/email/email_channel.h"
#include "core/channels/log/channel_log.h"
#include "core/config/config_parse.h"
#include "core/config/config_paths.h"
#include "core/contract/platform.h"
#include "core/engine/monitor.h"

typedef struct {
    const ms_mail_transport *transport;
    ms_config_paths paths;
    const char *pid_path;
    ms_config cfg;
    ms_notifier notifier;
    ms_email_channel *email;
    ms_monitor *monitor;
} daemon_state;

/*
 * Comprueba primero que solo el administrador pueda modificar monitorsys.conf
 * (si otro usuario pudiera, podría subir sus propios umbrales) y después lo lee
 * y lo valida. Si falla, `out` queda con los valores por defecto.
 */
static bool load_config(const char *path, ms_config *out, ms_error *err) {
    ms_config_init(out);
    return ms_file_check_secure(path, MS_FILE_PUBLIC, err) && ms_config_load(path, out, err);
}

static void log_config(const daemon_state *d, const char *what) {
    ms_logf(MS_LOG_INFO, "%s: %s (intervalo %u s, cooldown %u s, histéresis %g %%)", what,
            d->paths.conf, d->cfg.interval_sec, d->cfg.cooldown_sec, d->cfg.hysteresis_pct);
}

/* Si la nueva configuración no es válida, se conserva la anterior. */
static void reload(daemon_state *d) {
    ms_config fresh;
    ms_error err = {0};
    if (!load_config(d->paths.conf, &fresh, &err)) {
        ms_logf(MS_LOG_ERR, "recarga rechazada, se mantiene la configuración anterior: %s",
                err.msg);
        return;
    }
    ms_config_free(&d->cfg);
    d->cfg = fresh;
    log_config(d, "configuración recargada");
    ms_daemon_setup_email(d->email, &d->cfg, d->paths.smtp);
}

static bool start_engine(daemon_state *d, ms_error *err) {
    ms_notifier_init(&d->notifier);
    ms_notifier_add(&d->notifier, ms_channel_log()); /* syslog siempre primero */
    d->email = ms_email_channel_create(d->transport);
    d->monitor = d->email != NULL ? ms_monitor_create(&d->notifier) : NULL;
    if (d->monitor == NULL) {
        ms_email_channel_destroy(d->email);
        ms_error_set(err, 0, "memoria insuficiente al crear el monitor");
        return false;
    }
    ms_notifier_add(&d->notifier, ms_email_channel_as_channel(d->email));
    ms_daemon_setup_email(d->email, &d->cfg, d->paths.smtp);
    return true;
}

static bool start(daemon_state *d, const ms_daemon_options *opts, ms_error *err) {
    if (!ms_env_is_admin()) {
        ms_error_set(err, 0, "monitorsysd debe ejecutarse con privilegios de administrador");
        return false;
    }
    d->pid_path = opts->pid_file != NULL ? opts->pid_file : ms_env_pid_file();
    if (!ms_config_paths_resolve(opts->config_dir, &d->paths, err) ||
        !ms_service_init_signals(err) || !load_config(d->paths.conf, &d->cfg, err) ||
        !ms_service_acquire_pid_file(d->pid_path, err)) {
        return false;
    }
    if (!start_engine(d, err)) {
        ms_service_release_pid_file(d->pid_path);
        return false;
    }
    log_config(d, "monitorsysd iniciado");
    return true;
}

/* Espera hasta `deadline` atendiendo recargas. Devuelve false si se pide parar. */
static bool wait_until(daemon_state *d, uint64_t deadline) {
    for (uint64_t now = ms_clock_now_ns(); now < deadline; now = ms_clock_now_ns()) {
        ms_wake wake = ms_service_wait(deadline - now);
        if (wake == MS_WAKE_STOP) {
            return false;
        }
        if (wake == MS_WAKE_RELOAD) {
            reload(d);
        }
    }
    return true;
}

static void run_loop(daemon_state *d) {
    for (;;) {
        uint64_t cycle_start = ms_clock_now_ns();
        ms_error err = {0};
        if (!ms_monitor_tick(d->monitor, &d->cfg, &err)) {
            ms_logf(MS_LOG_ERR, "ciclo de vigilancia fallido: %s", err.msg);
        }
        uint64_t interval = (uint64_t)d->cfg.interval_sec * MS_NS_PER_SEC;
        if (!wait_until(d, cycle_start + interval)) {
            return;
        }
    }
}

static void stop(daemon_state *d) {
    ms_monitor_destroy(d->monitor);
    ms_notifier_destroy(&d->notifier);
    ms_email_channel_destroy(d->email);
    ms_service_release_pid_file(d->pid_path);
    ms_logf(MS_LOG_INFO, "monitorsysd detenido");
}

int ms_daemon_run(const ms_mail_transport *transport, const ms_daemon_options *opts,
                  ms_error *err) {
    daemon_state d;
    memset(&d, 0, sizeof d);
    d.transport = transport;
    ms_config_init(&d.cfg);
    if (!start(&d, opts, err)) {
        ms_logf(MS_LOG_ERR, "no se puede iniciar monitorsysd: %s", err->msg);
        ms_config_free(&d.cfg);
        return MS_DAEMON_EXIT_FAILURE;
    }
    run_loop(&d);
    stop(&d);
    ms_config_free(&d.cfg);
    return MS_DAEMON_EXIT_OK;
}
