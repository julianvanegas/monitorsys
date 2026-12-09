/*
 * monitorsysctl de extremo a extremo sobre la plataforma fake: solo root
 * set con recarga del daemon, smtp set con contraseña
 * sin eco, show sin contraseña y test-email con el error exacto.
 */
#include <stdlib.h>

#include "apps/monitorsysctl/ctl.h"
#include "fake_transport.h"
#include "platform/fake/fake_platform.h"
#include "test.h"

#define CONF "./fake-etc/monitorsys.conf"
#define SMTP "./fake-etc/smtp.conf"
#define PID "./fake-run/monitorsys.pid"
#define OUT_MAX 8192

static const char BASE[] = "[general]\nintervalo_seg = 2\n[global]\ncpu_pct_max = 80\n";
static const char SMTP_OK[] = "servidor = smtp.example.com\npuerto = 465\ntls = smtps\n"
                              "usuario = alertas@example.com\npassword = s3creta\n"
                              "destino = admin@example.com\n";

typedef struct {
    ms_fake *fake;
    fake_transport ft;
    char out[OUT_MAX];
    char err[OUT_MAX];
} world;

static void setup(world *w, bool admin, bool daemon_running) {
    w->fake = ms_fake_create();
    ms_fake_set_admin(w->fake, admin);
    ms_fake_put_file(w->fake, CONF, BASE, MS_FILE_PUBLIC);
    fake_transport_init(&w->ft);
    if (daemon_running) {
        ms_service_acquire_pid_file(PID, NULL);
    }
}

static void teardown(world *w) {
    fake_transport_free(&w->ft);
    ms_fake_destroy(w->fake);
}

static void slurp(FILE *f, char *buf) {
    rewind(f);
    size_t n = fread(buf, 1, OUT_MAX - 1, f);
    buf[n] = '\0';
    fclose(f);
}

/* Ejecuta monitorsysctl con los argumentos dados y captura su salida. */
static int run(world *w, int argc, const char **argv) {
    ms_ctl_args args;
    ms_error perr = {0};
    if (!ms_ctl_parse_args(argc, (char **)argv, &args, &perr)) {
        snprintf(w->err, OUT_MAX, "%s", perr.msg);
        return MS_CTL_EXIT_USAGE;
    }
    FILE *out = tmpfile();
    FILE *err = tmpfile();
    ms_mail_transport transport = fake_transport_as(&w->ft);
    int rc = ms_ctl_run(&transport, &args, out, err);
    slurp(out, w->out);
    slurp(err, w->err);
    return rc;
}

static void test_non_admin_is_rejected(void) {
    world w;
    setup(&w, false, true);
    const char *argv[] = {"monitorsysctl", "set", "cpu_pct_max", "99"};
    CHECK_EQ_INT(run(&w, 4, argv), MS_CTL_EXIT_ERROR);
    CHECK_CONTAINS(w.err, "solo el administrador");
    CHECK_STR(ms_fake_file_text(w.fake, CONF, NULL), BASE); /* sin cambios */
    teardown(&w);
}

static void test_set_saves_and_reloads_daemon(void) {
    world w;
    setup(&w, true, true);
    const char *argv[] = {"monitorsysctl", "set", "mem_mb_max", "8192"};
    CHECK_EQ_INT(run(&w, 4, argv), MS_CTL_EXIT_OK);
    ms_file_kind kind;
    const char *text = ms_fake_file_text(w.fake, CONF, &kind);
    CHECK_CONTAINS(text, "mem_mb_max        = 8192\n");
    CHECK_CONTAINS(text, "cpu_pct_max       = 80");
    CHECK_EQ_INT(kind, MS_FILE_PUBLIC);
    CHECK_CONTAINS(w.out, "Se pidió al daemon que recargue");
    teardown(&w);
}

static void test_set_without_daemon_warns(void) {
    world w;
    setup(&w, true, false);
    const char *argv[] = {"monitorsysctl", "set", "cpu_pct_max", "0"}; /* 0 quita el umbral */
    CHECK_EQ_INT(run(&w, 4, argv), MS_CTL_EXIT_OK);
    CHECK_CONTAINS(w.err, "aviso: el daemon no está en ejecución");
    CHECK(strstr(ms_fake_file_text(w.fake, CONF, NULL), "cpu_pct_max") == NULL);
    teardown(&w);
}

static void test_invalid_value_changes_nothing(void) {
    world w;
    setup(&w, true, true);
    const char *argv[] = {"monitorsysctl", "set", "intervalo_seg", "0"};
    CHECK_EQ_INT(run(&w, 4, argv), MS_CTL_EXIT_ERROR);
    CHECK_CONTAINS(w.err, "'intervalo_seg' = '0': debe ser un entero entre 1 y 3600");
    CHECK_STR(ms_fake_file_text(w.fake, CONF, NULL), BASE);
    teardown(&w);
}

static void test_smtp_set_interactive(void) {
    world w;
    setup(&w, true, true);
    const char *inputs[] = {"smtp.example.com", "587", "starttls", "alertas@example.com",
                            "s3creta pass", "admin@example.com, ops@example.com"};
    for (size_t i = 0; i < 6; i++) {
        ms_fake_add_input(w.fake, inputs[i]);
    }
    const char *argv[] = {"monitorsysctl", "smtp", "set"};
    CHECK_EQ_INT(run(&w, 3, argv), MS_CTL_EXIT_OK);
    CHECK_EQ_INT(ms_fake_hidden_prompts(w.fake), 1); /* solo la contraseña, sin eco */
    ms_file_kind kind;
    const char *text = ms_fake_file_text(w.fake, SMTP, &kind);
    CHECK_EQ_INT(kind, MS_FILE_SECRET);
    CHECK_CONTAINS(text, "tls      = starttls");
    CHECK_CONTAINS(text, "password = s3creta pass");
    CHECK_CONTAINS(text, "destino  = admin@example.com, ops@example.com");
    CHECK(strstr(w.out, "s3creta") == NULL && strstr(w.err, "s3creta") == NULL);
    CHECK_CONTAINS(w.out, "set canales");
    teardown(&w);
}

static void test_smtp_set_keeps_and_retries(void) {
    world w;
    setup(&w, true, false);
    ms_fake_put_file(w.fake, SMTP, SMTP_OK, MS_FILE_SECRET);
    const char *inputs[] = {"", "", "tls-falso", "starttls", "", "", ""};
    for (size_t i = 0; i < 7; i++) {
        ms_fake_add_input(w.fake, inputs[i]);
    }
    const char *argv[] = {"monitorsysctl", "smtp", "set"};
    CHECK_EQ_INT(run(&w, 3, argv), MS_CTL_EXIT_OK);
    CHECK_CONTAINS(w.err, "sin TLS no se envía");
    const char *text = ms_fake_file_text(w.fake, SMTP, NULL);
    CHECK_CONTAINS(text, "password = s3creta"); /* Intro conservó la contraseña */
    CHECK_CONTAINS(text, "tls      = starttls");
    teardown(&w);
}

static void test_smtp_set_cancelled_writes_nothing(void) {
    world w;
    setup(&w, true, false);
    ms_fake_add_input(w.fake, "smtp.example.com"); /* luego, fin de la entrada */
    const char *argv[] = {"monitorsysctl", "smtp", "set"};
    CHECK_EQ_INT(run(&w, 3, argv), MS_CTL_EXIT_ERROR);
    CHECK_CONTAINS(w.err, "no se guardó nada");
    CHECK(ms_fake_file_text(w.fake, SMTP, NULL) == NULL);
    teardown(&w);
}

static void test_show_never_prints_password(void) {
    world w;
    setup(&w, true, false);
    ms_fake_put_file(w.fake, SMTP, SMTP_OK, MS_FILE_SECRET);
    const char *show[] = {"monitorsysctl", "show"};
    CHECK_EQ_INT(run(&w, 2, show), MS_CTL_EXIT_OK);
    CHECK_CONTAINS(w.out, "cpu_pct_max       = 80");
    CHECK_CONTAINS(w.out, "contraseña ********");
    CHECK(strstr(w.out, "s3creta") == NULL);
    teardown(&w);
}

static void test_test_email(void) {
    world w;
    setup(&w, true, false);
    ms_fake_put_file(w.fake, SMTP, SMTP_OK, MS_FILE_SECRET);
    const char *argv[] = {"monitorsysctl", "test-email"};
    CHECK_EQ_INT(run(&w, 2, argv), MS_CTL_EXIT_OK);
    CHECK_EQ_INT(w.ft.sent, 1);
    CHECK_CONTAINS(w.ft.last_message.data, "Subject: [monitorsys] Correo de prueba desde fake-host");
    CHECK_CONTAINS(w.out, "Correo de prueba enviado");

    w.ft.fail_with = "Login denied; respuesta del servidor: 535 5.7.8 Authentication failed";
    CHECK_EQ_INT(run(&w, 2, argv), MS_CTL_EXIT_ERROR);
    CHECK_CONTAINS(w.err, "535 5.7.8 Authentication failed");
    teardown(&w);
}

int main(void) {
    RUN_TEST(test_non_admin_is_rejected);
    RUN_TEST(test_set_saves_and_reloads_daemon);
    RUN_TEST(test_set_without_daemon_warns);
    RUN_TEST(test_invalid_value_changes_nothing);
    RUN_TEST(test_smtp_set_interactive);
    RUN_TEST(test_smtp_set_keeps_and_retries);
    RUN_TEST(test_smtp_set_cancelled_writes_nothing);
    RUN_TEST(test_show_never_prints_password);
    RUN_TEST(test_test_email);
    return ms_test_report("ctl");
}
