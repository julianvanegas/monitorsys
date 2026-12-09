#include "apps/monitorsysd/email_setup.h"

#include "core/contract/platform.h"

#define RECIPIENTS_TEXT_MAX 512

void ms_daemon_setup_email(ms_email_channel *email, const ms_config *cfg, const char *smtp_path) {
    if (!(cfg->channels & MS_CHANNEL_EMAIL)) {
        ms_email_channel_configure(email, NULL);
        return;
    }
    ms_smtp_config smtp;
    ms_error err = {0};
    if (!ms_smtp_load(smtp_path, &smtp, &err)) {
        ms_email_channel_configure(email, NULL);
        ms_logf(MS_LOG_ERR, "correo desactivado: %s", err.msg);
        return;
    }
    char to[RECIPIENTS_TEXT_MAX];
    ms_smtp_recipients_text(&smtp, to, sizeof to);
    ms_email_channel_configure(email, &smtp);
    ms_logf(MS_LOG_INFO, "correo activado: %s:%u (%s), destino %s", smtp.server,
            (unsigned)smtp.port, ms_tls_mode_name(smtp.tls), to);
    ms_smtp_wipe(&smtp);
}
