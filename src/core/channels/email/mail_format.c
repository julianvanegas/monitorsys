#include "core/channels/email/mail_format.h"

#include <stdio.h>

#include "core/base/escape.h"
#include "core/base/timefmt.h"
#include "core/monitoring/metric.h"

#define SUBJECT_MAX 160
#define SUBJECT_COMMAND_MAX 41
#define BODY_COMMAND_MAX 900 /* las líneas de un correo no deben pasar de 998 bytes */
#define VALUE_MAX 32
#define DATE_MAX 48

void ms_ascii_safe(const char *src, char *dst, size_t size) {
    if (size == 0) {
        return;
    }
    size_t i = 0;
    for (; src[i] != '\0' && i + 1 < size; i++) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = (c >= 0x20 && c < 0x7f) ? (char)c : '?';
    }
    dst[i] = '\0';
}

static void headers(ms_strbuf *out, const ms_smtp_config *smtp, int64_t now_s,
                    const char *subject) {
    static unsigned sequence = 0; /* solo se construyen correos desde un hilo */
    char date[DATE_MAX];
    char recipients[MS_SMTP_MAX_RECIPIENTS * (MS_SMTP_ADDR_MAX + 2)];
    ms_format_rfc5322(now_s, date, sizeof date);
    ms_smtp_recipients_text(smtp, recipients, sizeof recipients);
    ms_strbuf_printf(out,
                     "Date: %s\r\nFrom: monitorsys <%s>\r\nTo: %s\r\nSubject: %s\r\n"
                     "Message-ID: <monitorsys.%lld.%u@%s>\r\nMIME-Version: 1.0\r\n"
                     "Content-Type: text/plain; charset=UTF-8\r\n"
                     "Content-Transfer-Encoding: 8bit\r\n\r\n",
                     date, smtp->user, recipients, subject, (long long)now_s, ++sequence,
                     smtp->server);
}

static void alert_block(ms_strbuf *out, const ms_alert *a, size_t index, size_t count) {
    char when[MS_TIME_STR_MAX];
    char value[VALUE_MAX];
    char limit[VALUE_MAX];
    char command[BODY_COMMAND_MAX];
    char host[MS_HOST_MAX * 2];
    char user[MS_USER_MAX * 2];
    ms_escape_text(a->host, host, sizeof host);
    ms_escape_text(a->user, user, sizeof user);
    ms_format_utc(a->wall_time_s, when, sizeof when);
    ms_metric_format(a->metric, a->value, value, sizeof value);
    ms_metric_format(a->metric, a->limit, limit, sizeof limit);
    ms_escape_text(a->command, command, sizeof command);
    ms_strbuf_printf(out,
                     "Alerta %zu de %zu\r\n"
                     "  Fecha:    %s\r\n  Host:     %s\r\n  PID:      %ld\r\n"
                     "  Usuario:  %s\r\n  Comando:  %s\r\n  Métrica:  %s\r\n"
                     "  Valor:    %s\r\n  Umbral:   %s\r\n  Regla:    global\r\n\r\n",
                     index + 1, count, when, host, (long)a->pid, user, command,
                     ms_metric_name(a->metric), value, limit);
}

static void alert_subject(const ms_alert *alerts, size_t count, char *buf, size_t size) {
    char host[MS_HOST_MAX];
    ms_ascii_safe(alerts[0].host, host, sizeof host);
    if (count > 1) {
        snprintf(buf, size, "[monitorsys] %zu alertas en %.60s", count, host);
        return;
    }
    char command[SUBJECT_COMMAND_MAX];
    ms_ascii_safe(alerts[0].command, command, sizeof command);
    snprintf(buf, size, "[monitorsys] ALERTA %s en %.60s: PID %ld (%s)",
             ms_metric_name(alerts[0].metric), host, (long)alerts[0].pid, command);
}

bool ms_mail_alerts(const ms_smtp_config *smtp, int64_t now_s, const ms_alert *alerts,
                    size_t count, ms_strbuf *out) {
    if (count == 0) {
        return false;
    }
    char subject[SUBJECT_MAX];
    alert_subject(alerts, count, subject, sizeof subject);
    char host[MS_HOST_MAX];
    ms_ascii_safe(alerts[0].host, host, sizeof host);
    headers(out, smtp, now_s, subject);
    ms_strbuf_printf(out, "monitorsys detectó %zu violación(es) de umbral en %s.\r\n\r\n", count,
                     host);
    for (size_t i = 0; i < count; i++) {
        alert_block(out, &alerts[i], i, count);
    }
    ms_strbuf_puts(out, "-- \r\nmonitorsysd\r\n");
    return !out->failed;
}

bool ms_mail_test(const ms_smtp_config *smtp, const char *host, int64_t now_s, ms_strbuf *out) {
    char subject[SUBJECT_MAX];
    char safe_host[MS_HOST_MAX];
    char when[MS_TIME_STR_MAX];
    ms_ascii_safe(host, safe_host, sizeof safe_host);
    ms_format_utc(now_s, when, sizeof when);
    snprintf(subject, sizeof subject, "[monitorsys] Correo de prueba desde %.60s", safe_host);
    headers(out, smtp, now_s, subject);
    ms_strbuf_printf(out,
                     "Este es un correo de prueba enviado por monitorsysctl test-email.\r\n\r\n"
                     "  Fecha:    %s\r\n  Host:     %s\r\n  Servidor: %s:%u (%s)\r\n\r\n"
                     "Si lo recibes, las alertas de monitorsys llegarán a esta dirección.\r\n"
                     "-- \r\nmonitorsys\r\n",
                     when, safe_host, smtp->server, (unsigned)smtp->port,
                     ms_tls_mode_name(smtp->tls));
    return !out->failed;
}
