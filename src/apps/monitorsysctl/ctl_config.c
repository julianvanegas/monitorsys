/* Órdenes sobre monitorsys.conf: show y set. */
#include <string.h>

#include "apps/monitorsysctl/ctl.h"
#include "core/channels/email/smtp_config.h"
#include "core/config/config_parse.h"
#include "core/config/config_values.h"
#include "core/config/config_write.h"

#define RECIPIENTS_TEXT_MAX 512

static bool load(ms_ctl *ctl, ms_config *cfg) {
    ms_error err = {0};
    if (!ms_config_load(ctl->paths.conf, cfg, &err)) {
        fprintf(ctl->err, "monitorsysctl: %s\n", err.msg);
        return false;
    }
    return true;
}

/* Serializa, comprueba que el texto vuelve a leerse igual de bien con el
 * analizador del daemon y lo escribe de forma atómica. */
static bool save(ms_ctl *ctl, const ms_config *cfg) {
    ms_strbuf text;
    ms_strbuf_init(&text);
    ms_config check;
    ms_error err = {0};
    bool ok = ms_config_serialize(cfg, &text) &&
              ms_config_parse(text.data, text.len, &check, &err);
    if (ok) {
        ms_config_free(&check);
        ok = ms_file_write_atomic(ctl->paths.conf, text.data, text.len, MS_FILE_PUBLIC, &err);
    } else if (err.msg[0] == '\0') {
        ms_error_set(&err, 0, "memoria insuficiente");
    }
    ms_strbuf_free(&text);
    if (!ok) {
        fprintf(ctl->err, "monitorsysctl: no se guardó la configuración: %s\n", err.msg);
    }
    return ok;
}

int ms_ctl_edit(ms_ctl *ctl, const ms_ctl_args *args) {
    ms_config cfg;
    if (!load(ctl, &cfg)) {
        return MS_CTL_EXIT_ERROR;
    }
    ms_error err = {0};
    bool ok = ms_config_apply(&cfg, NULL, args->key, args->value, 0, &err);
    if (!ok) {
        fprintf(ctl->err, "monitorsysctl: %s\n", err.msg);
    } else if ((ok = save(ctl, &cfg))) {
        fprintf(ctl->out, "Guardado en %s.\n", ctl->paths.conf);
        ms_ctl_notify_daemon(ctl);
    }
    ms_config_free(&cfg);
    return ok ? MS_CTL_EXIT_OK : MS_CTL_EXIT_ERROR;
}

static void show_email(ms_ctl *ctl) {
    ms_smtp_config smtp;
    ms_error err = {0};
    if (!ms_smtp_load(ctl->paths.smtp, &smtp, &err)) {
        fprintf(ctl->out, "\n# correo (%s): no disponible: %s\n", ctl->paths.smtp, err.msg);
        return;
    }
    char to[RECIPIENTS_TEXT_MAX];
    ms_smtp_recipients_text(&smtp, to, sizeof to);
    fprintf(ctl->out, "\n# correo (%s): %s:%u (%s), usuario %s, destino %s, contraseña ********\n",
            ctl->paths.smtp, smtp.server, (unsigned)smtp.port, ms_tls_mode_name(smtp.tls),
            smtp.user, to);
    ms_smtp_wipe(&smtp);
}

int ms_ctl_show(ms_ctl *ctl) {
    ms_config cfg;
    if (!load(ctl, &cfg)) {
        return MS_CTL_EXIT_ERROR;
    }
    ms_strbuf text;
    ms_strbuf_init(&text);
    bool ok = ms_config_serialize(&cfg, &text);
    if (ok) {
        fprintf(ctl->out, "# %s\n%s", ctl->paths.conf, text.data);
        show_email(ctl);
    }
    ms_strbuf_free(&text);
    ms_config_free(&cfg);
    return ok ? MS_CTL_EXIT_OK : MS_CTL_EXIT_ERROR;
}
