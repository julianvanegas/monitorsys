/*
 * Ciclo de vida completo del daemon sobre la plataforma fake: arranque, alertas,
 * recarga en caliente, recarga inválida, configuración insegura,
 * segunda instancia y parada ordenada.
 */
#include "apps/monitorsysd/daemon.h"
#include "fake_transport.h"
#include "platform/fake/fake_platform.h"
#include "test.h"

#define SEC MS_NS_PER_SEC
#define CONF "./fake-etc/monitorsys.conf"
#define PID "./fake-run/monitorsys.pid"

static const char CPU_50[] = "[general]\nintervalo_seg = 2\n[global]\ncpu_pct_max = 50\n";
static const char CPU_200[] = "[general]\nintervalo_seg = 2\n[global]\ncpu_pct_max = 200\n";

static fake_transport mail; /* transporte de los tests; se reinicia en setup() */

/* Plataforma fake con un proceso al 100 % de CPU y la configuración dada. */
static ms_fake *setup(const char *config) {
    fake_transport_free(&mail);
    fake_transport_init(&mail);
    ms_fake *fake = ms_fake_create();
    ms_fake_set_admin(fake, true);
    if (config != NULL) {
        ms_fake_put_file(fake, CONF, config, MS_FILE_PUBLIC);
    }
    ms_fake_spawn(fake, 10, "ana", "burn");
    ms_fake_set_cpu_load(fake, 10, 100);
    return fake;
}

static int run(ms_error *err) {
    ms_daemon_options opts = {NULL, NULL};
    ms_mail_transport transport = fake_transport_as(&mail);
    memset(err, 0, sizeof *err);
    return ms_daemon_run(&transport, &opts, err);
}

/* Cuenta las líneas del registro de un nivel que contienen `needle`. */
static size_t count_logs(const ms_fake *fake, ms_log_level level, const char *needle) {
    size_t n = 0;
    for (size_t i = 0; i < ms_fake_log_count(fake); i++) {
        ms_log_level l;
        const char *msg = ms_fake_log_message(fake, i, &l);
        n += l == level && strstr(msg, needle) != NULL;
    }
    return n;
}

static void test_runs_alerts_and_stops_cleanly(void) {
    ms_fake *fake = setup(CPU_50);
    ms_fake_schedule(fake, 20 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "monitorsysd iniciado"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "pid=10"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "monitorsysd detenido"), 1);
    CHECK(!ms_fake_pid_locked(fake));
    CHECK(ms_fake_file_text(fake, PID, NULL) == NULL);
    ms_fake_destroy(fake);
}

static void test_reload_applies_new_threshold(void) {
    ms_fake *fake = setup(CPU_200);
    ms_fake_schedule_file(fake, 8 * SEC, CONF, CPU_50);
    ms_fake_schedule(fake, 9 * SEC, MS_WAKE_RELOAD);
    ms_fake_schedule(fake, 20 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "configuración recargada"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "umbral=\"50.0%\""), 1);
    /* La alerta llega en el primer ciclo tras la recarga (segundo 10), no antes. */
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "fecha=2026-12-09T00:16:50Z"), 1);
    ms_fake_destroy(fake);
}

static void test_invalid_reload_keeps_previous_config(void) {
    ms_fake *fake = setup(CPU_200);
    ms_fake_schedule_file(fake, 4 * SEC, CONF, "[general]\nintervalo_seg = cero\n");
    ms_fake_schedule(fake, 5 * SEC, MS_WAKE_RELOAD);
    ms_fake_schedule(fake, 20 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_ERR, "recarga rechazada"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_ERR, "línea 2"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "ALERTA"), 0); /* sigue en 200 % */
    ms_fake_destroy(fake);
}

static void test_refuses_to_start_with_bad_or_missing_config(void) {
    ms_error err;
    ms_fake *fake = setup(NULL);
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_FAILURE);
    CHECK_CONTAINS(err.msg, "monitorsys.conf");
    CHECK(!ms_fake_pid_locked(fake));
    ms_fake_destroy(fake);

    fake = setup("[global]\ncpu_pct_max = mucho\n");
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_FAILURE);
    CHECK_CONTAINS(err.msg, "cpu_pct_max");
    CHECK_EQ_INT(count_logs(fake, MS_LOG_ERR, "no se puede iniciar"), 1);
    ms_fake_destroy(fake);
}

static void test_insecure_config_is_rejected(void) {
    ms_fake *fake = setup(CPU_50);
    ms_fake_set_file_insecure(fake, CONF, true);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_FAILURE);
    CHECK_CONTAINS(err.msg, "modificable por otros");
    ms_fake_destroy(fake);
}

static void test_requires_admin_and_single_instance(void) {
    ms_error err;
    ms_fake *fake = setup(CPU_50);
    ms_fake_set_admin(fake, false);
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_FAILURE);
    CHECK_CONTAINS(err.msg, "administrador");
    ms_fake_destroy(fake);

    fake = setup(CPU_50);
    CHECK(ms_service_acquire_pid_file(PID, &err));
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_FAILURE);
    CHECK_CONTAINS(err.msg, "ya hay otro monitorsysd");
    ms_fake_destroy(fake);
}

static void test_custom_paths(void) {
    ms_fake *fake = setup(NULL);
    ms_fake_put_file(fake, "/opt/ms/monitorsys.conf", CPU_50, MS_FILE_PUBLIC);
    ms_fake_schedule(fake, 4 * SEC, MS_WAKE_STOP);
    ms_daemon_options opts = {"/opt/ms", "/tmp/ms.pid"};
    ms_error err = {0};
    ms_mail_transport transport = fake_transport_as(&mail);
    CHECK_EQ_INT(ms_daemon_run(&transport, &opts, &err),
                 MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "/opt/ms/monitorsys.conf"), 1);
    ms_fake_destroy(fake);
}

#define SMTP "./fake-etc/smtp.conf"

static const char CPU_50_EMAIL[] = "[general]\nintervalo_seg = 2\ncanales = syslog, email\n"
                                   "[global]\ncpu_pct_max = 50\n";
static const char SMTP_OK[] = "servidor = smtp.example.com\npuerto = 465\ntls = smtps\n"
                              "usuario = alertas@example.com\npassword = s3creta\n"
                              "destino = admin@example.com\n";

static void test_email_alert_is_queued_and_sent_in_background(void) {
    ms_fake *fake = setup(CPU_50_EMAIL);
    ms_fake_put_file(fake, SMTP, SMTP_OK, MS_FILE_SECRET);
    ms_fake_schedule(fake, 10 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "correo activado: smtp.example.com:465"), 1);
    /* El daemon terminó sin haber enviado nada: el correo estaba en la cola. */
    CHECK_EQ_INT(mail.attempts, 0);
    CHECK_EQ_INT(ms_fake_pending_jobs(fake), 1);
    CHECK_EQ_INT(ms_fake_run_jobs(fake), 1);
    CHECK_EQ_INT(mail.sent, 1);
    CHECK_CONTAINS(mail.last_message.data, "PID:      10");
    CHECK_STR(mail.last_password, "s3creta");
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "correo de alerta enviado a admin@example.com"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "pid=10"), 1); /* syslog, además */
    ms_fake_destroy(fake);
}

static void test_smtp_failure_is_logged_and_monitoring_continues(void) {
    ms_fake *fake = setup(CPU_50_EMAIL);
    ms_fake_put_file(fake, SMTP, SMTP_OK, MS_FILE_SECRET);
    mail.fail_with = "Failed to connect to smtp.example.com port 465: Connection refused";
    ms_fake_schedule(fake, 10 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    ms_fake_run_jobs(fake);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "pid=10"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_ERR, "Connection refused"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "monitorsysd detenido"), 1);
    ms_fake_destroy(fake);
}

static void test_insecure_or_incomplete_smtp_disables_email_only(void) {
    ms_fake *fake = setup(CPU_50_EMAIL);
    ms_fake_put_file(fake, SMTP, SMTP_OK, MS_FILE_PUBLIC); /* legible por todos */
    ms_fake_schedule(fake, 10 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_ERR, "correo desactivado"), 1);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_WARNING, "pid=10"), 1);
    CHECK_EQ_INT(ms_fake_pending_jobs(fake), 0);
    ms_fake_destroy(fake);

    fake = setup(CPU_50_EMAIL);
    ms_fake_put_file(fake, SMTP, "servidor = smtp.example.com\n", MS_FILE_SECRET);
    ms_fake_schedule(fake, 4 * SEC, MS_WAKE_STOP);
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_ERR, "falta 'usuario'"), 1);
    ms_fake_destroy(fake);
}

static void test_reload_enables_email(void) {
    ms_fake *fake = setup(CPU_200);
    ms_fake_put_file(fake, SMTP, SMTP_OK, MS_FILE_SECRET);
    ms_fake_schedule_file(fake, 3 * SEC, CONF, CPU_50_EMAIL);
    ms_fake_schedule(fake, 4 * SEC, MS_WAKE_RELOAD);
    ms_fake_schedule(fake, 10 * SEC, MS_WAKE_STOP);
    ms_error err;
    CHECK_EQ_INT(run(&err), MS_DAEMON_EXIT_OK);
    CHECK_EQ_INT(count_logs(fake, MS_LOG_INFO, "correo activado"), 1);
    CHECK_EQ_INT(ms_fake_run_jobs(fake), 1);
    ms_fake_destroy(fake);
}

int main(void) {
    RUN_TEST(test_runs_alerts_and_stops_cleanly);
    RUN_TEST(test_reload_applies_new_threshold);
    RUN_TEST(test_invalid_reload_keeps_previous_config);
    RUN_TEST(test_refuses_to_start_with_bad_or_missing_config);
    RUN_TEST(test_insecure_config_is_rejected);
    RUN_TEST(test_requires_admin_and_single_instance);
    RUN_TEST(test_custom_paths);
    RUN_TEST(test_email_alert_is_queued_and_sent_in_background);
    RUN_TEST(test_smtp_failure_is_logged_and_monitoring_continues);
    RUN_TEST(test_insecure_or_incomplete_smtp_disables_email_only);
    RUN_TEST(test_reload_enables_email);
    fake_transport_free(&mail);
    return ms_test_report("daemon");
}
