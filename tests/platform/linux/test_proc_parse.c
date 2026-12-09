/* Analizadores puros de /proc frente a entradas reales y hostiles. */
#include "platform/linux/proc_parse.h"
#include "test.h"

#define STAT_TAIL " R 1 1 1 0 -1 4194560 100 0 0 0 250 50 0 0 20 0 1 0 12345 1000000 777 18446744073709551615"

static bool parse(const char *line, ms_linux_stat *st) {
    return ms_linux_parse_stat(line, strlen(line), st);
}

static void test_regular_stat_line(void) {
    ms_linux_stat st;
    CHECK(parse("42 (bash)" STAT_TAIL "\n", &st));
    CHECK_STR(st.comm, "bash");
    CHECK_EQ_INT(st.utime_ticks, 250);
    CHECK_EQ_INT(st.stime_ticks, 50);
    CHECK_EQ_INT(st.start_ticks, 12345);
    CHECK_EQ_INT(st.rss_pages, 777);
}

static void test_names_with_spaces_and_parentheses(void) {
    ms_linux_stat st;
    CHECK(parse("7 (a) b (c)" STAT_TAIL, &st));
    CHECK_STR(st.comm, "a) b (c");
    CHECK_EQ_INT(st.utime_ticks, 250);
    CHECK_EQ_INT(st.rss_pages, 777);
    CHECK(parse("8 ()))" STAT_TAIL, &st));
    CHECK_STR(st.comm, "))");
    CHECK(parse("9 (x 1 2 3 4)" STAT_TAIL, &st));
    CHECK_STR(st.comm, "x 1 2 3 4");
    CHECK_EQ_INT(st.start_ticks, 12345);
}

static void test_malformed_stat_lines(void) {
    ms_linux_stat st;
    CHECK(!parse("", &st));
    CHECK(!parse("12 bash R 1", &st));
    CHECK(!parse("12 (bash R 1 2 3", &st));
    CHECK(!parse("12 )bash( R" STAT_TAIL, &st));
    CHECK(!parse("12 (bash) R 1 1 1 0 -1 4194560 100 0 0 0 250", &st)); /* truncada */
    CHECK(!parse("12 (bash) R 1 1 1 0 -1 4194560 100 0 0 0 x 50 0 0 20 0 1 0 1 1 1", &st));
}

static void test_cmdline(void) {
    char cmd[64];
    char exe[16];
    const char raw[] = "/usr/bin/python3\0-m\0http.server\0";
    ms_linux_parse_cmdline(raw, sizeof raw - 1, cmd, sizeof cmd, exe, sizeof exe);
    CHECK_STR(cmd, "/usr/bin/python3 -m http.server");
    CHECK_STR(exe, "python3");

    const char title[] = "postgres: checkpointer   ";
    ms_linux_parse_cmdline(title, sizeof title - 1, cmd, sizeof cmd, exe, sizeof exe);
    CHECK_STR(exe, "postgres: check"); /* truncado al tamaño del búfer */

    ms_linux_parse_cmdline("", 0, cmd, sizeof cmd, exe, sizeof exe);
    CHECK_STR(cmd, "");
    CHECK_STR(exe, "");

    char tiny[8];
    const char long_args[] = "abc\0defghijkl\0";
    ms_linux_parse_cmdline(long_args, sizeof long_args - 1, tiny, sizeof tiny, exe, sizeof exe);
    CHECK_STR(tiny, "abc def");
}

static void test_meminfo(void) {
    uint64_t total = 0;
    uint64_t avail = 0;
    CHECK(ms_linux_parse_meminfo("MemTotal:       16314420 kB\nMemFree:  100 kB\n"
                                 "MemAvailable:   8000000 kB\n",
                                 &total, &avail));
    CHECK_EQ_INT(total, 16314420ULL * 1024);
    CHECK_EQ_INT(avail, 8000000ULL * 1024);
    CHECK(ms_linux_parse_meminfo("MemTotal: 10 kB\nMemFree: 4 kB\n", &total, &avail));
    CHECK_EQ_INT(avail, 4 * 1024);
    CHECK(!ms_linux_parse_meminfo("MemFree: 4 kB\n", &total, &avail));
    CHECK(!ms_linux_parse_meminfo("MemTotal: kB\n", &total, &avail));
}

static void test_loadavg(void) {
    double load[3];
    CHECK(ms_linux_parse_loadavg("0.52 1.10 12.00 2/345 6789\n", load));
    CHECK_NEAR(load[0], 0.52, 1e-9);
    CHECK_NEAR(load[2], 12.0, 1e-9);
    CHECK(!ms_linux_parse_loadavg("0.52 x 1", load));
    CHECK(!ms_linux_parse_loadavg("", load));
}

static void test_ticks(void) {
    CHECK_EQ_INT(ms_linux_ticks_to_ns(150, 100), 1500000000ULL);
    CHECK_EQ_INT(ms_linux_ticks_to_ns(1, 3), 333333333ULL);
    CHECK_EQ_INT(ms_linux_ticks_to_ns(5, 0), 0);
}

int main(void) {
    RUN_TEST(test_regular_stat_line);
    RUN_TEST(test_names_with_spaces_and_parentheses);
    RUN_TEST(test_malformed_stat_lines);
    RUN_TEST(test_cmdline);
    RUN_TEST(test_meminfo);
    RUN_TEST(test_loadavg);
    RUN_TEST(test_ticks);
    return ms_test_report("proc_parse");
}
