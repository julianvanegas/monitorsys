/* Órdenes de correo: smtp set (con la petición interactiva de campos) y test-email. */
#include <stdlib.h>
#include <string.h>

#include "apps/monitorsysctl/ctl.h"
#include "core/base/str.h"
#include "core/base/strbuf.h"
#include "core/channels/email/mail_format.h"
#include "core/channels/email/smtp_config.h"
#include "core/config/config_parse.h"
#include "core/contract/platform.h"

#define RECIPIENTS_TEXT_MAX 512

/* ---- Petición interactiva de los campos de smtp.conf ----
 * Pide cada campo mostrando el valor actual entre corchetes (Intro lo conserva;
 * la contraseña nunca se muestra). Cada valor se valida al momento y se repite
 * la pregunta hasta tres veces. La contraseña se lee sin eco. */

#define MAX_ATTEMPTS 3
#define LINE_MAX_LEN 1024
#define CURRENT_MAX (MS_SMTP_MAX_RECIPIENTS * (MS_SMTP_ADDR_MAX + 2))
#define PROMPT_MAX (CURRENT_MAX + 128)

typedef struct {
    const char *key;
    const char *label;
    bool secret;
} field_spec;

static const field_spec FIELDS[] = {
    {"servidor", "Servidor SMTP", false},
    {"puerto", "Puerto", false},
    {"tls", "TLS (smtps o starttls)", false},
    {"usuario", "Usuario (dirección de correo; también es el remitente)", false},
    {"password", "Contraseña", true},
    {"destino", "Destinatarios (separados por comas)", false},
};

static void current_value(const ms_smtp_config *s, const char *key, char *buf, size_t size) {
    buf[0] = '\0';
    if (strcmp(key, "servidor") == 0) {
        ms_strlcpy(buf, s->server, size);
    } else if (strcmp(key, "puerto") == 0) {
        snprintf(buf, size, "%u", (unsigned)s->port);
    } else if (strcmp(key, "tls") == 0) {
        ms_strlcpy(buf, ms_tls_mode_name(s->tls), size);
    } else if (strcmp(key, "usuario") == 0) {
        ms_strlcpy(buf, s->user, size);
    } else if (strcmp(key, "password") == 0) {
        ms_strlcpy(buf, s->password[0] ? "********" : "", size);
    } else if (strcmp(key, "destino") == 0) {
        ms_smtp_recipients_text(s, buf, size);
    }
}

static void build_prompt(const field_spec *f, const char *current, char *buf, size_t size) {
    if (f->secret) {
        snprintf(buf, size, "%s (no se muestra)%s: ", f->label,
                 current[0] ? " [Intro = conservar la actual]" : "");
    } else if (current[0]) {
        snprintf(buf, size, "%s [%s]: ", f->label, current);
    } else {
        snprintf(buf, size, "%s: ", f->label);
    }
}

/* Valida y asigna una respuesta. Las de campos no secretos se recortan. */
static bool accept(ms_smtp_config *s, const field_spec *f, char *line, ms_error *err) {
    const char *value = line;
    char trimmed[LINE_MAX_LEN];
    if (!f->secret) {
        const char *b = line;
        const char *e = line + strlen(line);
        ms_trim_span(&b, &e);
        ms_strlcpy_n(trimmed, sizeof trimmed, b, (size_t)(e - b));
        value = trimmed;
    }
    return ms_smtp_set_field(s, f->key, value, err);
}

static bool ask_field(FILE *err, ms_smtp_config *s, const field_spec *f) {
    char current[CURRENT_MAX];
    char prompt[PROMPT_MAX];
    char line[LINE_MAX_LEN];
    current_value(s, f->key, current, sizeof current);
    build_prompt(f, current, prompt, sizeof prompt);
    for (int attempt = 0; attempt < MAX_ATTEMPTS; attempt++) {
        if (!ms_terminal_read_line(prompt, !f->secret, line, sizeof line)) {
            fprintf(err, "monitorsysctl: entrada cancelada; no se guardó nada\n");
            return false;
        }
        if (line[0] == '\0' && current[0] != '\0') {
            return true; /* se conserva el valor actual */
        }
        ms_error e = {0};
        bool ok = line[0] != '\0' && accept(s, f, line, &e);
        ms_secure_zero(line, sizeof line);
        if (ok) {
            return true;
        }
        fprintf(err, "  %s\n", line[0] == '\0' && e.msg[0] == '\0' ? "valor obligatorio" : e.msg);
    }
    fprintf(err, "monitorsysctl: demasiados intentos para '%s'; no se guardó nada\n", f->key);
    return false;
}

static bool prompt_smtp(FILE *err, ms_smtp_config *smtp) {
    for (size_t i = 0; i < sizeof FIELDS / sizeof FIELDS[0]; i++) {
        if (!ask_field(err, smtp, &FIELDS[i])) {
            return false;
        }
    }
    return true;
}

/* ---- Órdenes ---- */

/* Punto de partida de "smtp set": lo que haya en smtp.conf, aunque esté incompleto. */
static void load_existing(ms_ctl *ctl, ms_smtp_config *smtp) {
    char *text = NULL;
    size_t len = 0;
    ms_error err = {0};
    ms_smtp_init(smtp);
    if (!ms_file_read(ctl->paths.smtp, MS_SMTP_FILE_MAX, &text, &len, &err)) {
        return;
    }
    if (!ms_smtp_parse(text, len, false, smtp, &err)) {
        fprintf(ctl->err, "aviso: se ignora el smtp.conf actual: %s\n", err.msg);
    }
    ms_secure_zero(text, len);
    free(text);
}

static bool write_smtp(ms_ctl *ctl, const ms_smtp_config *smtp) {
    ms_strbuf text;
    ms_strbuf_init(&text);
    ms_error err = {0};
    bool ok = ms_smtp_serialize(smtp, &text) &&
              ms_file_write_atomic(ctl->paths.smtp, text.data, text.len, MS_FILE_SECRET, &err);
    ms_strbuf_wipe_free(&text);
    if (!ok) {
        fprintf(ctl->err, "monitorsysctl: no se guardó smtp.conf: %s\n",
                err.msg[0] ? err.msg : "memoria insuficiente");
    }
    return ok;
}

static void hint_email_channel(ms_ctl *ctl) {
    ms_config cfg;
    ms_error err = {0};
    if (ms_config_load(ctl->paths.conf, &cfg, &err) &&
        !(cfg.channels & MS_CHANNEL_EMAIL)) {
        fprintf(ctl->out, "El canal de correo está desactivado. Actívalo con:\n"
                          "  monitorsysctl set canales \"syslog, email\"\n");
    }
    ms_config_free(&cfg);
}

int ms_ctl_smtp_set(ms_ctl *ctl) {
    ms_smtp_config smtp;
    load_existing(ctl, &smtp);
    fprintf(ctl->out, "Configuración de correo (%s). Intro conserva el valor entre corchetes.\n",
            ctl->paths.smtp);
    fflush(ctl->out);
    ms_error err = {0};
    bool ok = prompt_smtp(ctl->err, &smtp);
    if (ok && !(ok = ms_smtp_check_complete(&smtp, &err))) {
        fprintf(ctl->err, "monitorsysctl: %s\n", err.msg);
    }
    ok = ok && write_smtp(ctl, &smtp);
    ms_smtp_wipe(&smtp);
    if (!ok) {
        return MS_CTL_EXIT_ERROR;
    }
    fprintf(ctl->out, "Guardado en %s (permisos 0600, solo root).\n", ctl->paths.smtp);
    hint_email_channel(ctl);
    ms_ctl_notify_daemon(ctl);
    fprintf(ctl->out, "Prueba el envío con: monitorsysctl test-email\n");
    return MS_CTL_EXIT_OK;
}

static bool load_smtp(ms_ctl *ctl, ms_smtp_config *smtp) {
    ms_error err = {0};
    if (!ms_smtp_load(ctl->paths.smtp, smtp, &err)) {
        fprintf(ctl->err, "monitorsysctl: %s\n", err.msg);
        return false;
    }
    return true;
}

static bool send_test(ms_ctl *ctl, const ms_smtp_config *smtp, ms_error *err) {
    char host[MS_HOST_MAX] = "desconocido";
    ms_env_hostname(host, sizeof host);
    ms_strbuf mail;
    ms_strbuf_init(&mail);
    bool ok = ms_mail_test(smtp, host, ms_clock_wall_s(), &mail);
    if (!ok) {
        ms_error_set(err, 0, "memoria insuficiente");
    } else {
        ok = ctl->transport->send(ctl->transport->ctx, smtp, mail.data, mail.len, err);
    }
    ms_strbuf_free(&mail);
    return ok;
}

int ms_ctl_test_email(ms_ctl *ctl) {
    ms_smtp_config smtp;
    if (!load_smtp(ctl, &smtp)) {
        return MS_CTL_EXIT_ERROR;
    }
    char to[RECIPIENTS_TEXT_MAX];
    ms_smtp_recipients_text(&smtp, to, sizeof to);
    fprintf(ctl->out, "Enviando un correo de prueba a %s mediante %s:%u (%s)...\n", to,
            smtp.server, (unsigned)smtp.port, ms_tls_mode_name(smtp.tls));
    fflush(ctl->out);
    ms_error err = {0};
    bool ok = send_test(ctl, &smtp, &err);
    ms_smtp_wipe(&smtp);
    if (!ok) {
        fprintf(ctl->err, "monitorsysctl: no se pudo enviar el correo de prueba: %s\n", err.msg);
        return MS_CTL_EXIT_ERROR;
    }
    fprintf(ctl->out, "Correo de prueba enviado. Revisa la bandeja de entrada de %s.\n", to);
    return MS_CTL_EXIT_OK;
}
