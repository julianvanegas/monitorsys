/* Canal del registro del sistema: una línea WARNING por alerta, antes que los demás canales. */
#include "core/alerting/notifier.h"
#include "core/channels/log/channel_log.h"
#include "platform/fake/fake_platform.h"
#include "recording_channel.h"
#include "test.h"

static ms_alert sample_alert(int32_t pid) {
    ms_alert a;
    memset(&a, 0, sizeof a);
    a.pid = pid;
    a.metric = MS_METRIC_CPU;
    a.value = 100;
    a.limit = 80;
    return a;
}

static void test_one_warning_line_per_alert(void) {
    ms_fake *fake = ms_fake_create();
    ms_channel log = ms_channel_log();
    ms_alert alerts[2] = {sample_alert(77), sample_alert(78)};
    ms_error err = {0};
    CHECK(log.deliver(log.ctx, alerts, 2, &err));
    ms_log_level level;
    CHECK_EQ_INT(ms_fake_log_count(fake), 2);
    CHECK_CONTAINS(ms_fake_log_message(fake, 0, &level), "pid=77");
    CHECK_EQ_INT(level, MS_LOG_WARNING);
    CHECK_CONTAINS(ms_fake_log_message(fake, 1, NULL), "pid=78");
    ms_fake_destroy(fake);
}

static void test_syslog_before_other_channels(void) {
    ms_fake *fake = ms_fake_create();
    recording_channel email;
    recording_channel_init(&email);
    ms_notifier n;
    ms_notifier_init(&n);
    ms_notifier_add(&n, ms_channel_log());
    ms_notifier_add(&n, recording_channel_as_channel(&email, "email"));
    email.fail = true; /* aunque el correo falle, la alerta ya está en el registro */
    ms_alert a = sample_alert(77);
    ms_notifier_dispatch(&n, &a, 1);
    ms_log_level level;
    CHECK_EQ_INT(ms_fake_log_count(fake), 2);
    CHECK_CONTAINS(ms_fake_log_message(fake, 0, &level), "ALERTA");
    CHECK_EQ_INT(level, MS_LOG_WARNING);
    CHECK_CONTAINS(ms_fake_log_message(fake, 1, &level), "canal 'email' falló");
    CHECK_EQ_INT(level, MS_LOG_ERR);
    ms_notifier_destroy(&n);
    recording_channel_free(&email);
    ms_fake_destroy(fake);
}

int main(void) {
    RUN_TEST(test_one_warning_line_per_alert);
    RUN_TEST(test_syslog_before_other_channels);
    return ms_test_report("channel_log");
}
