#include "core/config/config_parse.h"
#include "core/config/config_values.h"
#include "platform/fake/fake_platform.h"
#include "test.h"

static const char SECTIONED_EXAMPLE[] = "[general]\n"
                                   "intervalo_seg     = 2\n"
                                   "cooldown_seg      = 600\n"
                                   "histeresis_pct    = 10\n"
                                   "canales           = syslog, email\n"
                                   "excluir           = systemd, kthreadd\n"
                                   "\n"
                                   "[global]\n"
                                   "cpu_pct_max       = 80\n"
                                   "cpu_sostenido_seg = 30\n"
                                   "mem_mb_max        = 2048\n"
                                   "cputime_max_seg   = 3600\n"
                                   ;

static bool parse(const char *text, ms_config *cfg, ms_error *err) {
    memset(err, 0, sizeof *err);
    return ms_config_parse(text, strlen(text), cfg, err);
}

static void test_spec_example(void) {
    ms_config cfg;
    ms_error err;
    CHECK(parse(SECTIONED_EXAMPLE, &cfg, &err));
    CHECK_EQ_INT(cfg.interval_sec, 2);
    CHECK_EQ_INT(cfg.cooldown_sec, 600);
    CHECK_NEAR(cfg.hysteresis_pct, 10.0, 1e-9);
    CHECK_EQ_INT(cfg.channels, MS_CHANNEL_SYSLOG | MS_CHANNEL_EMAIL);
    CHECK_EQ_INT(cfg.exclude.count, 2);
    CHECK(ms_name_list_contains(&cfg.exclude, "kthreadd"));
    CHECK_NEAR(cfg.limits.cpu_pct, 80.0, 1e-9);
    CHECK_EQ_INT(cfg.limits.cpu_sustain_ns, 30 * MS_NS_PER_SEC);
    CHECK_EQ_INT(cfg.limits.mem_bytes, 2048 * MS_BYTES_PER_MB);
    CHECK_EQ_INT(cfg.limits.cputime_ns, 3600 * MS_NS_PER_SEC);
    ms_config_free(&cfg);
}

static void test_defaults(void) {
    ms_config cfg;
    ms_error err;
    CHECK(parse("", &cfg, &err));
    CHECK_EQ_INT(cfg.interval_sec, 2);
    CHECK_EQ_INT(cfg.cooldown_sec, 600);
    CHECK_NEAR(cfg.hysteresis_pct, 10.0, 1e-9);
    CHECK_EQ_INT(cfg.channels, MS_CHANNEL_SYSLOG);
    CHECK_EQ_INT(cfg.limits.set, 0);
    ms_config_free(&cfg);
}

static void test_syslog_cannot_be_disabled(void) {
    ms_config cfg;
    ms_error err;
    CHECK(parse("[general]\ncanales = email\n", &cfg, &err));
    CHECK_EQ_INT(cfg.channels, MS_CHANNEL_SYSLOG | MS_CHANNEL_EMAIL);
    ms_config_free(&cfg);
}

static void expect_error(const char *text, const char *fragment) {
    ms_config cfg;
    ms_error err;
    CHECK(!parse(text, &cfg, &err));
    CHECK_CONTAINS(err.msg, fragment);
}

static void test_validation_errors_explain_what_failed(void) {
    expect_error("[general]\nintervalo_seg = 0\n", "entre 1 y 3600");
    expect_error("[general]\nintervalo_seg = abc\n", "'intervalo_seg' = 'abc'");
    expect_error("[general]\nhisteresis_pct = 100\n", "histeresis_pct");
    expect_error("[general]\ncanales = syslog, sms\n", "canal desconocido 'sms'");
    expect_error("[general]\nexcluir = a,,b\n", "excluir");
    expect_error("[general]\nfoo = 1\n", "clave desconocida 'foo'");
    expect_error("[global]\ncpu_pct_max = -1\n", "mayor que 0");
    expect_error("[global]\nmem_mb_max = -5\n", "mem_mb_max");
    expect_error("[global]\ncpu_pct_max = 80\ncpu_pct_max = 90\n", "repetida");
    expect_error("[usuario.ana]\nmem_mb_max = 8192\n", "no hay reglas por usuario ni por programa");
    expect_error("[programa.postgres]\n", "los umbrales valen para todos los procesos");
    expect_error("[otra]\n", "sección desconocida");
    expect_error("[]\n", "sección desconocida");
    expect_error("intervalo_seg = 2\nintervalo_seg = 3\n", "clave 'intervalo_seg' repetida");
}

static void test_error_reports_line(void) {
    ms_config cfg;
    ms_error err;
    CHECK(!parse("[general]\nintervalo_seg = 2\n\ncooldown_seg = x\n", &cfg, &err));
    CHECK_EQ_INT(err.line, 4);
    CHECK_CONTAINS(err.msg, "línea 4");
}

static void test_load_through_file_store(void) {
    ms_fake *fake = ms_fake_create();
    ms_config cfg;
    ms_error err = {0};
    CHECK(!ms_config_load("/etc/monitorsys/monitorsys.conf", &cfg, &err));
    CHECK_CONTAINS(err.msg, "no se puede abrir");
    ms_fake_put_file(fake, "/etc/monitorsys/monitorsys.conf", "[general]\nintervalo_seg = 5\n",
                     MS_FILE_PUBLIC);
    CHECK(ms_config_load("/etc/monitorsys/monitorsys.conf", &cfg, &err));
    CHECK_EQ_INT(cfg.interval_sec, 5);
    ms_config_free(&cfg);
    ms_fake_destroy(fake);
}

/* El formato plano y el formato con secciones ([general] y [global]) son equivalentes. */
static void test_flat_and_sectioned_formats_are_equivalent(void) {
    const char flat[] = "intervalo_seg = 5\nexcluir = a\ncpu_pct_max = 80\nmem_mb_max = 100\n";
    const char sectioned[] = "[general]\nintervalo_seg = 5\nexcluir = a\n"
                             "[global]\ncpu_pct_max = 80\nmem_mb_max = 100\n";
    ms_config a;
    ms_config b;
    ms_error err;
    CHECK(parse(flat, &a, &err));
    CHECK(parse(sectioned, &b, &err));
    CHECK_EQ_INT(a.interval_sec, b.interval_sec);
    CHECK_EQ_INT(a.exclude.count, b.exclude.count);
    CHECK(memcmp(&a.limits, &b.limits, sizeof a.limits) == 0);
    ms_config_free(&a);
    ms_config_free(&b);
}

/* ms_config_apply: lo que usa "monitorsysctl set". */
static void test_apply_keys(void) {
    ms_config cfg;
    ms_error err = {0};
    CHECK(parse("excluir = a, b\ncpu_pct_max = 80\nmem_mb_max = 2048\n", &cfg, &err));
    CHECK(ms_config_apply(&cfg, NULL, "intervalo_seg", "5", 0, &err));
    CHECK_EQ_INT(cfg.interval_sec, 5);
    CHECK(ms_config_apply(&cfg, NULL, "cpu_pct_max", "90", 0, &err)); /* reemplaza */
    CHECK_NEAR(cfg.limits.cpu_pct, 90, 1e-9);
    CHECK(ms_config_apply(&cfg, NULL, "excluir", "c", 0, &err)); /* la lista se reemplaza */
    CHECK_EQ_INT(cfg.exclude.count, 1);
    CHECK(!ms_config_apply(&cfg, NULL, "cpu_pct_max", "mucho", 0, &err));
    CHECK_CONTAINS(err.msg, "'cpu_pct_max' = 'mucho': debe ser un número");
    CHECK(!ms_config_apply(&cfg, NULL, "foo", "1", 0, &err));
    CHECK_CONTAINS(err.msg, "clave desconocida 'foo' (válidas: intervalo_seg");
    CHECK(!ms_config_apply(&cfg, NULL, "usuario.ana.mem_mb_max", "1", 0, &err));
    CHECK_CONTAINS(err.msg, "no hay reglas por usuario ni por programa");
    CHECK(ms_config_apply(&cfg, NULL, "excluir", "", 0, &err)); /* vacía la lista */
    CHECK_EQ_INT(cfg.exclude.count, 0);
    ms_config_free(&cfg);
}

/* Un umbral a 0 deja de vigilarse (cpu_pct_max, mem_mb_max y cputime_max_seg). */
static void test_zero_disables_limit(void) {
    ms_config cfg;
    ms_error err = {0};
    CHECK(parse("cpu_pct_max = 80\nmem_mb_max = 2048\ncputime_max_seg = 60\n", &cfg, &err));
    CHECK(ms_config_apply(&cfg, NULL, "cpu_pct_max", "0", 0, &err));
    CHECK(ms_config_apply(&cfg, NULL, "cputime_max_seg", "0", 0, &err));
    CHECK_EQ_INT(cfg.limits.set, MS_LIMIT_BIT(MS_LIMIT_MEM));
    ms_config_free(&cfg);
    CHECK(parse("mem_mb_max = 0\n", &cfg, &err));
    CHECK_EQ_INT(cfg.limits.set, 0);
    ms_config_free(&cfg);
}

int main(void) {
    RUN_TEST(test_spec_example);
    RUN_TEST(test_defaults);
    RUN_TEST(test_syslog_cannot_be_disabled);
    RUN_TEST(test_validation_errors_explain_what_failed);
    RUN_TEST(test_error_reports_line);
    RUN_TEST(test_load_through_file_store);
    RUN_TEST(test_flat_and_sectioned_formats_are_equivalent);
    RUN_TEST(test_apply_keys);
    RUN_TEST(test_zero_disables_limit);
    return ms_test_report("config");
}
