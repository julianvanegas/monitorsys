#include "core/alerting/notifier.h"
#include "platform/fake/fake_platform.h"
#include "recording_channel.h"
#include "test.h"

static ms_alert sample_alert(void) {
    ms_alert a;
    memset(&a, 0, sizeof a);
    a.pid = 77;
    a.metric = MS_METRIC_CPU;
    a.value = 100;
    a.limit = 80;
    return a;
}

static void test_registration_order_and_batching(void) {
    recording_channel first;
    recording_channel second;
    recording_channel_init(&first);
    recording_channel_init(&second);
    ms_notifier n;
    ms_notifier_init(&n);
    CHECK(ms_notifier_add(&n, recording_channel_as_channel(&first, "syslog")));
    CHECK(ms_notifier_add(&n, recording_channel_as_channel(&second, "email")));

    ms_alert alerts[2] = {sample_alert(), sample_alert()};
    ms_notifier_dispatch(&n, alerts, 2);

    CHECK(first.last_order < second.last_order); /* el registrado primero, antes */
    CHECK_EQ_INT(second.deliveries, 1);          /* agrupado: una entrega por ciclo */
    CHECK_EQ_INT(second.received.count, 2);
    CHECK_EQ_INT(second.received.items[0].pid, 77);

    ms_notifier_destroy(&n);
    recording_channel_free(&first);
    recording_channel_free(&second);
}

static void test_failing_channel_is_logged_and_isolated(void) {
    ms_fake *fake = ms_fake_create();
    recording_channel broken;
    recording_channel ok;
    recording_channel_init(&broken);
    recording_channel_init(&ok);
    broken.fail = true;
    ms_notifier n;
    ms_notifier_init(&n);
    ms_notifier_add(&n, recording_channel_as_channel(&broken, "email"));
    ms_notifier_add(&n, recording_channel_as_channel(&ok, "webhook"));

    ms_alert a = sample_alert();
    ms_notifier_dispatch(&n, &a, 1);

    ms_log_level level;
    CHECK_EQ_INT(ms_fake_log_count(fake), 1);
    CHECK_CONTAINS(ms_fake_log_message(fake, 0, &level), "canal 'email' falló: fallo simulado");
    CHECK_EQ_INT(level, MS_LOG_ERR);
    CHECK_EQ_INT(ok.received.count, 1);

    ms_notifier_destroy(&n);
    recording_channel_free(&broken);
    recording_channel_free(&ok);
    ms_fake_destroy(fake);
}

static void test_no_alerts_no_delivery_and_capacity(void) {
    recording_channel rec;
    recording_channel_init(&rec);
    ms_notifier n;
    ms_notifier_init(&n);
    for (int i = 0; i < MS_NOTIFIER_MAX_CHANNELS; i++) {
        CHECK(ms_notifier_add(&n, recording_channel_as_channel(&rec, "r")));
    }
    CHECK(!ms_notifier_add(&n, recording_channel_as_channel(&rec, "r")));
    ms_notifier_dispatch(&n, NULL, 0);
    CHECK_EQ_INT(rec.deliveries, 0);
    ms_notifier_destroy(&n);
    recording_channel_free(&rec);
}

int main(void) {
    RUN_TEST(test_registration_order_and_batching);
    RUN_TEST(test_failing_channel_is_logged_and_isolated);
    RUN_TEST(test_no_alerts_no_delivery_and_capacity);
    return ms_test_report("notifier");
}
