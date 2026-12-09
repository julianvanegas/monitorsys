#include "core/channels/email/smtp_config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/base/str.h"
#include "core/config/keyval.h"

#define DEFAULT_PORT 465

void ms_smtp_init(ms_smtp_config *smtp) {
    memset(smtp, 0, sizeof *smtp);
    smtp->port = DEFAULT_PORT;
    smtp->tls = MS_TLS_SMTPS;
}

void ms_smtp_wipe(ms_smtp_config *smtp) {
    ms_secure_zero(smtp, sizeof *smtp);
}

const char *ms_tls_mode_name(ms_tls_mode mode) {
    return mode == MS_TLS_STARTTLS ? "starttls" : "smtps";
}

void ms_smtp_recipients_text(const ms_smtp_config *smtp, char *buf, size_t size) {
    if (size == 0) {
        return;
    }
    buf[0] = '\0';
    size_t used = 0;
    for (size_t i = 0; i < smtp->recipient_count && used < size; i++) {
        int n = snprintf(buf + used, size - used, "%s%s", i > 0 ? ", " : "", smtp->recipients[i]);
        if (n < 0) {
            return;
        }
        used += (size_t)n;
    }
}

typedef struct {
    ms_smtp_config *smtp;
    uint32_t seen; /* un bit por campo ya leído, para detectar repeticiones */
} parse_state;

static bool on_pair(void *user, const ms_kv *kv, ms_error *err) {
    parse_state *st = user;
    if (kv->value == NULL) {
        ms_error_set(err, kv->line, "smtp.conf no admite secciones ('[%s]')", kv->key);
        return false;
    }
    return ms_smtp_apply(st->smtp, &st->seen, kv->key, kv->value, kv->line, err);
}

bool ms_smtp_parse(const char *text, size_t len, bool require_complete, ms_smtp_config *out,
                   ms_error *err) {
    ms_smtp_init(out);
    parse_state st = {out, 0};
    bool ok = ms_kv_parse(text, len, on_pair, &st, err) &&
              (!require_complete || ms_smtp_check_complete(out, err));
    if (!ok) {
        ms_smtp_wipe(out);
        ms_smtp_init(out);
    }
    return ok;
}

bool ms_smtp_load(const char *path, ms_smtp_config *out,
                  ms_error *err) {
    ms_smtp_init(out);
    if (!ms_file_check_secure(path, MS_FILE_SECRET, err)) {
        return false;
    }
    char *text = NULL;
    size_t len = 0;
    if (!ms_file_read(path, MS_SMTP_FILE_MAX, &text, &len, err)) {
        return false;
    }
    bool ok = ms_smtp_parse(text, len, true, out, err);
    ms_secure_zero(text, len);
    free(text);
    return ok;
}

bool ms_smtp_serialize(const ms_smtp_config *smtp, ms_strbuf *out) {
    char recipients[MS_SMTP_MAX_RECIPIENTS * (MS_SMTP_ADDR_MAX + 2)];
    ms_smtp_recipients_text(smtp, recipients, sizeof recipients);
    return ms_strbuf_printf(out,
                            "servidor = %s\npuerto   = %u\ntls      = %s\nusuario  = %s\n"
                            "password = %s\ndestino  = %s\n",
                            smtp->server, (unsigned)smtp->port, ms_tls_mode_name(smtp->tls),
                            smtp->user, smtp->password, recipients);
}
