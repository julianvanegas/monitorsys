#include "core/channels/email/email_channel.h"

#include <stdlib.h>

#include "core/channels/email/mail_format.h"
#include "core/contract/platform.h"

#define RECIPIENTS_TEXT_MAX 512

struct ms_email_channel {
    const ms_mail_transport *transport;
    ms_smtp_config smtp;
    bool enabled;
};

/* Trabajo de envío: todo lo que necesita el hilo de fondo, sin estado compartido. */
typedef struct {
    ms_mail_transport transport; /* copia: el trabajo puede sobrevivir al canal */
    ms_smtp_config smtp;
    ms_strbuf message;
    size_t alert_count;
} send_job;

ms_email_channel *ms_email_channel_create(const ms_mail_transport *transport) {
    ms_email_channel *ch = calloc(1, sizeof *ch);
    if (ch != NULL) {
        ch->transport = transport;
        ms_smtp_init(&ch->smtp);
    }
    return ch;
}

void ms_email_channel_destroy(ms_email_channel *ch) {
    if (ch != NULL) {
        ms_smtp_wipe(&ch->smtp);
        free(ch);
    }
}

void ms_email_channel_configure(ms_email_channel *ch, const ms_smtp_config *smtp) {
    ms_smtp_wipe(&ch->smtp);
    ms_smtp_init(&ch->smtp);
    ch->enabled = smtp != NULL;
    if (smtp != NULL) {
        ch->smtp = *smtp;
    }
}

bool ms_email_channel_enabled(const ms_email_channel *ch) {
    return ch->enabled;
}

static void free_job(void *ptr) {
    send_job *job = ptr;
    ms_smtp_wipe(&job->smtp);
    ms_strbuf_free(&job->message);
    free(job);
}

static void run_job(void *ptr) {
    send_job *job = ptr;
    ms_error err = {0};
    char to[RECIPIENTS_TEXT_MAX];
    ms_smtp_recipients_text(&job->smtp, to, sizeof to);
    if (job->transport.send(job->transport.ctx, &job->smtp, job->message.data, job->message.len,
                            &err)) {
        ms_logf(MS_LOG_INFO, "correo de alerta enviado a %s (%zu alertas)", to,
                job->alert_count);
    } else {
        ms_logf(MS_LOG_ERR, "no se pudo enviar el correo de alerta a %s: %s", to,
                err.msg);
    }
    free_job(job);
}

static send_job *build_job(const ms_email_channel *ch, const ms_alert *alerts, size_t count) {
    send_job *job = calloc(1, sizeof *job);
    if (job == NULL) {
        return NULL;
    }
    job->transport = *ch->transport;
    job->smtp = ch->smtp;
    job->alert_count = count;
    ms_strbuf_init(&job->message);
    if (!ms_mail_alerts(&job->smtp, alerts[0].wall_time_s, alerts, count, &job->message)) {
        free_job(job);
        return NULL;
    }
    return job;
}

static bool deliver(void *ctx, const ms_alert *alerts, size_t count, ms_error *err) {
    ms_email_channel *ch = ctx;
    if (!ch->enabled || count == 0) {
        return true;
    }
    send_job *job = build_job(ch, alerts, count);
    if (job == NULL) {
        ms_error_set(err, 0, "memoria insuficiente al preparar el correo");
        return false;
    }
    if (!ms_executor_submit(run_job, free_job, job)) {
        free_job(job);
        ms_error_set(err, 0, "cola de correo llena: se descartan %zu alertas (constan en syslog)",
                     count);
        return false;
    }
    return true;
}

ms_channel ms_email_channel_as_channel(ms_email_channel *ch) {
    ms_channel channel = {.name = "email", .ctx = ch, .deliver = deliver, .destroy = NULL};
    return channel;
}
