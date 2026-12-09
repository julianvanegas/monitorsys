/* Canal de correo: no bloquea, agrupa por ciclo, aísla fallos y cola llena. */
#include "core/base/str.h"
#include "core/channels/email/email_channel.h"
#include "fake_transport.h"
#include "platform/fake/fake_platform.h"
#include "test.h"

typedef struct {
    ms_fake *fake;
    fake_transport ft;
    ms_mail_transport transport;
    ms_email_channel *email;
    ms_channel channel;
} world;

static void setup(world *w) {
    w->fake = ms_fake_create();
    fake_transport_init(&w->ft);
    w->transport = fake_transport_as(&w->ft);
    w->email = ms_email_channel_create(&w->transport);
    w->channel = ms_email_channel_as_channel(w->email);
    ms_smtp_config s;
    ms_smtp_init(&s);
    ms_strlcpy(s.server, "smtp.example.com", sizeof s.server);
    ms_strlcpy(s.user, "a@example.com", sizeof s.user);
    ms_strlcpy(s.password, "clave", sizeof s.password);
    ms_strlcpy(s.recipients[0], "b@example.com", sizeof s.recipients[0]);
    s.recipient_count = 1;
    ms_email_channel_configure(w->email, &s);
}

static void teardown(world *w) {
    ms_email_channel_destroy(w->email);
    fake_transport_free(&w->ft);
    ms_fake_destroy(w->fake);
}

static bool deliver(world *w, size_t n) {
    ms_alert alerts[3];
    memset(alerts, 0, sizeof alerts);
    for (size_t i = 0; i < n; i++) {
        alerts[i].pid = (int32_t)(100 + i);
    }
    ms_error err = {0};
    return w->channel.deliver(w->channel.ctx, alerts, n, &err);
}

static void test_deliver_does_not_send_synchronously(void) {
    world w;
    setup(&w);
    CHECK(deliver(&w, 3));
    CHECK_EQ_INT(w.ft.attempts, 0); /* aún no se ha enviado nada */
    CHECK_EQ_INT(ms_fake_pending_jobs(w.fake), 1);
    ms_fake_run_jobs(w.fake);
    CHECK_EQ_INT(w.ft.sent, 1); /* un solo correo con las tres alertas */
    CHECK_CONTAINS(w.ft.last_message.data, "Alerta 3 de 3");
    teardown(&w);
}

static void test_job_keeps_config_snapshot(void) {
    world w;
    setup(&w);
    CHECK(deliver(&w, 1));
    ms_email_channel_configure(w.email, NULL); /* una recarga lo desactiva */
    CHECK(!ms_email_channel_enabled(w.email));
    CHECK(deliver(&w, 1)); /* desactivado: se ignora sin error */
    ms_fake_run_jobs(w.fake);
    CHECK_EQ_INT(w.ft.sent, 1);
    CHECK_STR(w.ft.last_server, "smtp.example.com");
    teardown(&w);
}

static void test_full_queue_reports_error(void) {
    world w;
    setup(&w);
    ms_fake_set_executor_capacity(w.fake, 1);
    CHECK(deliver(&w, 1));
    ms_alert a;
    memset(&a, 0, sizeof a);
    ms_error err = {0};
    CHECK(!w.channel.deliver(w.channel.ctx, &a, 1, &err));
    CHECK_CONTAINS(err.msg, "cola de correo llena");
    teardown(&w); /* el trabajo pendiente se descarta y libera */
}

static void test_failure_is_logged_as_err(void) {
    world w;
    setup(&w);
    w.ft.fail_with = "535 5.7.8 Authentication credentials invalid";
    CHECK(deliver(&w, 1));
    ms_fake_run_jobs(w.fake);
    ms_log_level level;
    CHECK_EQ_INT(ms_fake_log_count(w.fake), 1);
    CHECK_CONTAINS(ms_fake_log_message(w.fake, 0, &level), "535 5.7.8");
    CHECK_EQ_INT(level, MS_LOG_ERR);
    CHECK(strstr(ms_fake_log_message(w.fake, 0, NULL), "clave") == NULL);
    teardown(&w);
}

int main(void) {
    RUN_TEST(test_deliver_does_not_send_synchronously);
    RUN_TEST(test_job_keeps_config_snapshot);
    RUN_TEST(test_full_queue_reports_error);
    RUN_TEST(test_failure_is_logged_as_err);
    return ms_test_report("email_channel");
}
