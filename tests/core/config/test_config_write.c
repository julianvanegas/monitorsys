/* Escritura de monitorsys.conf: el texto generado vuelve a leerse igual. */
#include "core/config/config_parse.h"
#include "core/config/config_write.h"
#include "test.h"

static const char SECTIONED[] = "[general]\nintervalo_seg = 3\ncooldown_seg = 0\nhisteresis_pct = 12.5\n"
                           "canales = syslog, email\nexcluir = systemd, kthreadd\n"
                           "[global]\ncpu_pct_max = 80.25\ncpu_sostenido_seg = 30\nmem_mb_max = 2048\n"
                           "cputime_max_seg = 3600\n";

static void test_round_trip(void) {
    ms_config a;
    ms_config b;
    ms_error err;
    CHECK(ms_config_parse(SECTIONED, strlen(SECTIONED), &a, &err));
    ms_strbuf text;
    ms_strbuf_init(&text);
    CHECK(ms_config_serialize(&a, &text));
    CHECK(ms_config_parse(text.data, text.len, &b, &err));
    CHECK_EQ_INT(b.interval_sec, 3);
    CHECK_EQ_INT(b.cooldown_sec, 0);
    CHECK_NEAR(b.hysteresis_pct, 12.5, 1e-9);
    CHECK_EQ_INT(b.channels, a.channels);
    CHECK_EQ_INT(b.exclude.count, 2);
    CHECK(memcmp(&a.limits, &b.limits, sizeof a.limits) == 0);
    CHECK(strchr(text.data, '#') == NULL); /* sin comentarios */
    ms_strbuf_free(&text);
    ms_config_free(&a);
    ms_config_free(&b);
}

static void test_decimal_format(void) {
    char buf[48];
    ms_format_decimal(80.0, buf, sizeof buf);
    CHECK_STR(buf, "80");
    ms_format_decimal(12.5, buf, sizeof buf);
    CHECK_STR(buf, "12.5");
    ms_format_decimal(100000.0, buf, sizeof buf);
    CHECK_STR(buf, "100000");
    ms_format_decimal(0.000000001, buf, sizeof buf);
    CHECK_STR(buf, "0.000000001");
}

int main(void) {
    RUN_TEST(test_round_trip);
    RUN_TEST(test_decimal_format);
    return ms_test_report("config_write");
}
