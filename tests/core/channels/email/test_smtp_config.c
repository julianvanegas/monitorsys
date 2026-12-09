/* smtp.conf: lectura, validación de cada campo, permisos y escritura. */
#include "core/channels/email/smtp_config.h"
#include "platform/fake/fake_platform.h"
#include "test.h"

static const char FULL[] = "servidor = smtp.example.com\n"
                           "puerto   = 587\n"
                           "tls      = starttls\n"
                           "usuario  = alertas@example.com\n"
                           "password = p@ss=word with spaces\n"
                           "destino  = admin@example.com, ops@example.com\n";

static bool parse(const char *text, bool complete, ms_smtp_config *s, ms_error *err) {
    memset(err, 0, sizeof *err);
    return ms_smtp_parse(text, strlen(text), complete, s, err);
}

static void test_full_file(void) {
    ms_smtp_config s;
    ms_error err;
    CHECK(parse(FULL, true, &s, &err));
    CHECK_STR(s.server, "smtp.example.com");
    CHECK_EQ_INT(s.port, 587);
    CHECK_EQ_INT(s.tls, MS_TLS_STARTTLS);
    CHECK_STR(s.user, "alertas@example.com");
    CHECK_STR(s.password, "p@ss=word with spaces");
    CHECK_EQ_INT(s.recipient_count, 2);
    CHECK_STR(s.recipients[1], "ops@example.com");
    char text[128];
    ms_smtp_recipients_text(&s, text, sizeof text);
    CHECK_STR(text, "admin@example.com, ops@example.com");
}

static void test_installed_template_is_incomplete(void) {
    const char tpl[] = "servidor =\npuerto = 465\ntls = smtps\nusuario =\npassword =\ndestino =\n";
    ms_smtp_config s;
    ms_error err;
    CHECK(parse(tpl, false, &s, &err));
    CHECK(!parse(tpl, true, &s, &err));
    CHECK_CONTAINS(err.msg, "falta 'servidor'");
}

static void expect_field_error(const char *key, const char *value, const char *fragment) {
    ms_smtp_config s;
    ms_smtp_init(&s);
    ms_error err = {0};
    CHECK(!ms_smtp_set_field(&s, key, value, &err));
    CHECK_CONTAINS(err.msg, fragment);
}

static void test_field_validation(void) {
    expect_field_error("servidor", "smtp example.com", "nombre de host no válido");
    expect_field_error("servidor", "-smtp.com", "nombre de host");
    expect_field_error("puerto", "0", "entre 1 y 65535");
    expect_field_error("puerto", "70000", "entre 1 y 65535");
    expect_field_error("tls", "none", "sin TLS no se envía");
    expect_field_error("usuario", "alertas", "dirección de correo");
    expect_field_error("usuario", "a@b@c.com", "dirección de correo");
    expect_field_error("destino", "admin@example.com, x y@z.com", "'x y@z.com'");
    expect_field_error("destino", "a@b.com,\r\nBcc: evil@x.com", "no es una dirección");
    expect_field_error("password", " lead", "espacios");
    expect_field_error("otra", "x", "clave desconocida");
}

static void test_password_never_in_errors(void) {
    ms_smtp_config s;
    ms_smtp_init(&s);
    ms_error err = {0};
    CHECK(!ms_smtp_set_field(&s, "password", "MiSecreto\x01", &err));
    CHECK(strstr(err.msg, "MiSecreto") == NULL);
    CHECK(!parse("password = topsecret\npassword = otra\n", false, &s, &err));
    CHECK(strstr(err.msg, "topsecret") == NULL);
    CHECK_CONTAINS(err.msg, "repetida");
}

static void test_structure_errors(void) {
    ms_smtp_config s;
    ms_error err;
    CHECK(!parse("[smtp]\nservidor = x.com\n", false, &s, &err));
    CHECK_CONTAINS(err.msg, "no admite secciones");
    CHECK(!parse("servidor = x.com\nremitente = a@b.com\n", false, &s, &err));
    CHECK_CONTAINS(err.msg, "línea 2");
    CHECK_CONTAINS(err.msg, "remitente");
}

static void test_serialize_round_trip(void) {
    ms_smtp_config a;
    ms_smtp_config b;
    ms_error err;
    CHECK(parse(FULL, true, &a, &err));
    ms_strbuf text;
    ms_strbuf_init(&text);
    CHECK(ms_smtp_serialize(&a, &text));
    CHECK(parse(text.data, true, &b, &err));
    CHECK(memcmp(&a, &b, sizeof a) == 0);
    ms_strbuf_wipe_free(&text);
}

static void test_load_requires_secret_file(void) { /* lo exigen el daemon y monitorsysctl */
    ms_fake *fake = ms_fake_create();
    ms_smtp_config s;
    ms_error err = {0};
    ms_fake_put_file(fake, "/etc/smtp.conf", FULL, MS_FILE_PUBLIC);
    CHECK(!ms_smtp_load("/etc/smtp.conf", &s, &err));
    CHECK_CONTAINS(err.msg, "legible por otros");
    ms_fake_put_file(fake, "/etc/smtp.conf", FULL, MS_FILE_SECRET);
    CHECK(ms_smtp_load("/etc/smtp.conf", &s, &err));
    ms_smtp_wipe(&s);
    CHECK_EQ_INT(s.password[0], 0);
    ms_fake_destroy(fake);
}

int main(void) {
    RUN_TEST(test_full_file);
    RUN_TEST(test_installed_template_is_incomplete);
    RUN_TEST(test_field_validation);
    RUN_TEST(test_password_never_in_errors);
    RUN_TEST(test_structure_errors);
    RUN_TEST(test_serialize_round_trip);
    RUN_TEST(test_load_requires_secret_file);
    return ms_test_report("smtp_config");
}
