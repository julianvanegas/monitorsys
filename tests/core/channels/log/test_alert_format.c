#include "core/base/escape.h"
#include "core/base/str.h"
#include "core/base/timefmt.h"
#include "core/channels/log/alert_format.h"
#include "test.h"

static void test_utc_format(void) {
    char buf[MS_TIME_STR_MAX];
    ms_format_utc(0, buf, sizeof buf);
    CHECK_STR(buf, "1970-01-01T00:00:00Z");
    ms_format_utc(951782400, buf, sizeof buf); /* día bisiesto */
    CHECK_STR(buf, "2000-02-29T00:00:00Z");
    ms_format_utc(1796774400 + 3661, buf, sizeof buf);
    CHECK_STR(buf, "2026-12-09T01:01:01Z");
    ms_format_utc(-1, buf, sizeof buf);
    CHECK_STR(buf, "1969-12-31T23:59:59Z");
}

static void test_escape(void) {
    char buf[64];
    ms_escape_text("a\"b\\c\nd", buf, sizeof buf);
    CHECK_STR(buf, "a\\\"b\\\\c?d");
    char tiny[4];
    ms_escape_text("\"\"\"\"", tiny, sizeof tiny);
    CHECK_STR(tiny, "\\\"");
}

static void test_line_has_all_minimum_fields(void) {
    ms_alert a;
    memset(&a, 0, sizeof a);
    a.wall_time_s = 1796774400;
    ms_strlcpy(a.host, "srv1", sizeof a.host);
    a.pid = 4242;
    ms_strlcpy(a.user, "ana", sizeof a.user);
    ms_strlcpy(a.command, "a) b (c --flag=\"x\"", sizeof a.command);
    a.metric = MS_METRIC_MEM;
    a.value = 4096.0 * MS_BYTES_PER_MB;
    a.limit = 2048.0 * MS_BYTES_PER_MB;

    char line[MS_ALERT_LINE_MAX];
    ms_alert_format_line(&a, line, sizeof line);
    CHECK_CONTAINS(line, "fecha=2026-12-09T00:00:00Z");
    CHECK_CONTAINS(line, "host=\"srv1\"");
    CHECK_CONTAINS(line, "pid=4242");
    CHECK_CONTAINS(line, "usuario=\"ana\"");
    CHECK_CONTAINS(line, "comando=\"a) b (c --flag=\\\"x\\\"\"");
    CHECK_CONTAINS(line, "metrica=memoria");
    CHECK_CONTAINS(line, "valor=\"4096.0 MB\"");
    CHECK_CONTAINS(line, "umbral=\"2048.0 MB\"");
    CHECK_CONTAINS(line, "regla=global");
}

static void test_metric_formats(void) {
    char buf[32];
    ms_metric_format(MS_METRIC_CPU, 99.96, buf, sizeof buf);
    CHECK_STR(buf, "100.0%");
    ms_metric_format(MS_METRIC_CPUTIME, 3600.0 * MS_NS_PER_SEC, buf, sizeof buf);
    CHECK_STR(buf, "3600 s");
    CHECK_STR(ms_metric_name(MS_METRIC_CPUTIME), "tiempo_cpu");
}

int main(void) {
    RUN_TEST(test_utc_format);
    RUN_TEST(test_escape);
    RUN_TEST(test_line_has_all_minimum_fields);
    RUN_TEST(test_metric_formats);
    return ms_test_report("alert_format");
}
