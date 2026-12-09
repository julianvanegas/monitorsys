#include "core/base/str.h"
#include "test.h"

static void test_strlcpy_truncates_and_terminates(void) {
    char buf[5];
    CHECK_EQ_INT(ms_strlcpy(buf, "abcdefgh", sizeof buf), 8);
    CHECK_STR(buf, "abcd");
    CHECK_EQ_INT(ms_strlcpy(buf, "ab", sizeof buf), 2);
    CHECK_STR(buf, "ab");
}

static void test_parse_u64(void) {
    uint64_t v = 0;
    CHECK(ms_parse_u64("0", &v) && v == 0);
    CHECK(ms_parse_u64("18446744073709551615", &v) && v == UINT64_MAX);
    CHECK(!ms_parse_u64("18446744073709551616", &v));
    CHECK(!ms_parse_u64("", &v));
    CHECK(!ms_parse_u64("-1", &v));
    CHECK(!ms_parse_u64("12a", &v));
    CHECK(!ms_parse_u64(" 1", &v));
}

static void test_parse_decimal(void) {
    double v = 0;
    CHECK(ms_parse_decimal("80", &v));
    CHECK_NEAR(v, 80.0, 1e-9);
    CHECK(ms_parse_decimal("12.25", &v));
    CHECK_NEAR(v, 12.25, 1e-9);
    CHECK(!ms_parse_decimal("1.", &v));
    CHECK(!ms_parse_decimal(".5", &v));
    CHECK(!ms_parse_decimal("1,5", &v));
    CHECK(!ms_parse_decimal("-3", &v));
    CHECK(!ms_parse_decimal("1e3", &v));
    CHECK(!ms_parse_decimal("1234567890123456", &v));
}

static void test_split_list(void) {
    const char *cursor = " syslog ,email,, x";
    const char *item;
    size_t len;
    const char *expected[] = {"syslog", "email", "", "x"};
    size_t n = 0;
    while (ms_split_next(&cursor, &item, &len)) {
        CHECK(n < 4);
        if (n < 4) {
            CHECK_EQ_INT(len, strlen(expected[n]));
            CHECK(strncmp(item, expected[n], len) == 0);
        }
        n++;
    }
    CHECK_EQ_INT(n, 4);
}

static void test_trim_span(void) {
    const char *text = "  \t hola \r";
    const char *b = text;
    const char *e = text + strlen(text);
    ms_trim_span(&b, &e);
    CHECK_EQ_INT(e - b, 4);
    CHECK(strncmp(b, "hola", 4) == 0);
}

int main(void) {
    RUN_TEST(test_strlcpy_truncates_and_terminates);
    RUN_TEST(test_parse_u64);
    RUN_TEST(test_parse_decimal);
    RUN_TEST(test_split_list);
    RUN_TEST(test_trim_span);
    return ms_test_report("str");
}
