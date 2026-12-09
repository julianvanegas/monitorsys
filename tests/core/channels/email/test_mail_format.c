/* Formato de los correos: cabeceras, campos mínimos y saneamiento. */
#include "core/base/str.h"
#include "core/base/timefmt.h"
#include "core/channels/email/mail_format.h"
#include "test.h"

static ms_smtp_config smtp(void) {
    ms_smtp_config s;
    ms_smtp_init(&s);
    ms_strlcpy(s.server, "smtp.example.com", sizeof s.server);
    ms_strlcpy(s.user, "alertas@example.com", sizeof s.user);
    ms_strlcpy(s.password, "x", sizeof s.password);
    ms_strlcpy(s.recipients[0], "admin@example.com", sizeof s.recipients[0]);
    ms_strlcpy(s.recipients[1], "ops@example.com", sizeof s.recipients[1]);
    s.recipient_count = 2;
    return s;
}

static ms_alert alert(int32_t pid, const char *command) {
    ms_alert a;
    memset(&a, 0, sizeof a);
    a.wall_time_s = 1796774400;
    ms_strlcpy(a.host, "srv1", sizeof a.host);
    a.pid = pid;
    ms_strlcpy(a.user, "ana", sizeof a.user);
    ms_strlcpy(a.command, command, sizeof a.command);
    a.metric = MS_METRIC_CPU;
    a.value = 100;
    a.limit = 80;
    return a;
}

static void test_single_alert_mail(void) { /* asunto y cuerpo completos */
    ms_smtp_config s = smtp();
    ms_alert a = alert(4242, "burn --fast");
    ms_strbuf m;
    ms_strbuf_init(&m);
    CHECK(ms_mail_alerts(&s, a.wall_time_s, &a, 1, &m));
    CHECK_CONTAINS(m.data, "Date: Wed, 09 Dec 2026 00:00:00 +0000\r\n");
    CHECK_CONTAINS(m.data, "From: monitorsys <alertas@example.com>\r\n");
    CHECK_CONTAINS(m.data, "To: admin@example.com, ops@example.com\r\n");
    CHECK_CONTAINS(m.data, "Subject: [monitorsys] ALERTA cpu en srv1: PID 4242 (burn --fast)\r\n");
    CHECK_CONTAINS(m.data, "Content-Type: text/plain; charset=UTF-8\r\n");
    CHECK_CONTAINS(m.data, "Content-Transfer-Encoding: 8bit\r\n\r\n"); /* fin de cabeceras */
    const char *fields[] = {"Fecha:    2026-12-09T00:00:00Z", "Host:     srv1", "PID:      4242",
                            "Usuario:  ana", "Comando:  burn --fast", "Métrica:  cpu",
                            "Valor:    100.0%", "Umbral:   80.0%", "Regla:    global"};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
        CHECK_CONTAINS(m.data, fields[i]);
    }
    ms_strbuf_free(&m);
}

static void test_batch_and_hostile_command(void) {
    ms_smtp_config s = smtp();
    ms_alert a[2] = {alert(1, "x\r\nBcc: evil@example.com"), alert(2, "ñandú")};
    ms_strbuf m;
    ms_strbuf_init(&m);
    CHECK(ms_mail_alerts(&s, 0, a, 2, &m));
    CHECK_CONTAINS(m.data, "Subject: [monitorsys] 2 alertas en srv1\r\n");
    CHECK_CONTAINS(m.data, "Alerta 2 de 2");
    CHECK_CONTAINS(m.data, "Comando:  x??Bcc: evil@example.com");
    CHECK(strstr(m.data, "\r\nBcc:") == NULL); /* no hay cabecera inyectada */
    CHECK_CONTAINS(m.data, "ñandú");           /* UTF-8 intacto en el cuerpo */
    ms_strbuf_free(&m);

    char subject[16];
    ms_ascii_safe("año\n", subject, sizeof subject);
    CHECK_STR(subject, "a??o?");
}

static void test_test_mail(void) {
    ms_smtp_config s = smtp();
    ms_strbuf m;
    ms_strbuf_init(&m);
    CHECK(ms_mail_test(&s, "srv1", 0, &m));
    CHECK_CONTAINS(m.data, "Subject: [monitorsys] Correo de prueba desde srv1\r\n");
    CHECK_CONTAINS(m.data, "smtp.example.com:465 (smtps)");
    CHECK(strstr(m.data, s.password) == NULL || strcmp(s.password, "x") == 0);
    ms_strbuf_free(&m);
    char date[48];
    ms_format_rfc5322(0, date, sizeof date);
    CHECK_STR(date, "Thu, 01 Jan 1970 00:00:00 +0000");
}

int main(void) {
    RUN_TEST(test_single_alert_mail);
    RUN_TEST(test_batch_and_hostile_command);
    RUN_TEST(test_test_mail);
    return ms_test_report("mail_format");
}
