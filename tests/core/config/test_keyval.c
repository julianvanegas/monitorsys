/* Lector "clave = valor" (core/config/keyval) y lectura de valores numéricos. */
#include <stdlib.h>

#include "core/config/keyval.h"
#include "test.h"

#define MAX_PAIRS 16

typedef struct {
    int count;
    bool header[MAX_PAIRS];
    char key[MAX_PAIRS][64];
    char value[MAX_PAIRS][64];
    int line[MAX_PAIRS];
} recorder;

static bool record(void *user, const ms_kv *kv, ms_error *err) {
    recorder *r = user;
    (void)err;
    if (r->count >= MAX_PAIRS) {
        return true;
    }
    int i = r->count++;
    r->header[i] = kv->value == NULL;
    r->line[i] = kv->line;
    snprintf(r->key[i], sizeof r->key[i], "%s", kv->key);
    snprintf(r->value[i], sizeof r->value[i], "%s", kv->value != NULL ? kv->value : "");
    return true;
}

static bool parse(const char *text, recorder *r, ms_error *err) {
    memset(r, 0, sizeof *r);
    memset(err, 0, sizeof *err);
    return ms_kv_parse(text, strlen(text), record, r, err);
}

static void test_pairs_and_headers(void) {
    recorder r;
    ms_error err;
    CHECK(parse("servidor = x\n\n[general]\r\n  intervalo_seg   =  2  \nk=\n", &r, &err));
    CHECK_EQ_INT(r.count, 4);
    CHECK_STR(r.key[0], "servidor");
    CHECK(r.header[1]);
    CHECK_STR(r.key[1], "general");
    CHECK_STR(r.key[2], "intervalo_seg");
    CHECK_STR(r.value[2], "2");
    CHECK_EQ_INT(r.line[2], 4);
    CHECK(!r.header[3]);
    CHECK_STR(r.value[3], "");
}

static void test_value_may_contain_equals_and_spaces(void) {
    recorder r;
    ms_error err;
    CHECK(parse("password = a=b c\n", &r, &err));
    CHECK_STR(r.value[0], "a=b c");
}

static void test_no_trailing_newline(void) {
    recorder r;
    ms_error err;
    CHECK(parse("cpu_pct_max=80", &r, &err));
    CHECK_EQ_INT(r.count, 1);
    CHECK_STR(r.value[0], "80");
}

static void test_syntax_errors(void) {
    recorder r;
    ms_error err;
    CHECK(!parse("[general\n", &r, &err));
    CHECK_CONTAINS(err.msg, "línea 1");
    CHECK(!parse("x = 1\ny sin igual\n", &r, &err));
    CHECK_EQ_INT(err.line, 2);
    CHECK(!parse("= valor\n", &r, &err));
    CHECK(!parse("mal-clave = 1\n", &r, &err));
    CHECK_CONTAINS(err.msg, "mal-clave");
    CHECK(!parse("# comentario = no\n", &r, &err));
    CHECK(!parse("k = a\x01" "b\n", &r, &err));
    CHECK_CONTAINS(err.msg, "caracteres de control");
}

static void test_rejects_nul_and_long_lines(void) {
    recorder r;
    ms_error err = {0};
    const char with_nul[] = "k = a\0b\n";
    CHECK(!ms_kv_parse(with_nul, sizeof with_nul - 1, record, &r, &err));
    CHECK_CONTAINS(err.msg, "nulo");

    size_t n = MS_KV_LINE_MAX + 10;
    char *long_line = malloc(n + 1);
    CHECK(long_line != NULL);
    if (long_line != NULL) {
        memset(long_line, 'a', n);
        long_line[0] = 'k';
        long_line[1] = '=';
        long_line[n] = '\0';
        CHECK(!parse(long_line, &r, &err));
        CHECK_CONTAINS(err.msg, "demasiado larga");
        free(long_line);
    }
}

static void test_numeric_values(void) {
    ms_error err = {0};
    uint64_t u = 0;
    double d = 0;
    ms_kv kv = {.line = 3, .key = "puerto", .value = "587"};
    CHECK(ms_kv_uint(&kv, 1, 65535, &u, &err));
    CHECK_EQ_INT(u, 587);
    kv.value = "70000";
    CHECK(!ms_kv_uint(&kv, 1, 65535, &u, &err));
    CHECK_CONTAINS(err.msg, "'puerto' = '70000': debe ser un entero entre 1 y 65535");
    CHECK_EQ_INT(err.line, 3);

    kv.key = "histeresis_pct";
    kv.value = "12.5";
    CHECK(ms_kv_decimal(&kv, 0.0, 99.0, false, &d, &err));
    CHECK_NEAR(d, 12.5, 1e-9);
    kv.value = "100";
    CHECK(!ms_kv_decimal(&kv, 0.0, 99.0, false, &d, &err));
    CHECK_CONTAINS(err.msg, "debe ser un número entre 0 y 99");
    kv.value = "0";
    CHECK(!ms_kv_decimal(&kv, 0.0, 99.0, true, &d, &err));
    CHECK_CONTAINS(err.msg, "debe ser un número mayor que 0 y hasta 99");
}

int main(void) {
    RUN_TEST(test_pairs_and_headers);
    RUN_TEST(test_value_may_contain_equals_and_spaces);
    RUN_TEST(test_no_trailing_newline);
    RUN_TEST(test_syntax_errors);
    RUN_TEST(test_rejects_nul_and_long_lines);
    RUN_TEST(test_numeric_values);
    return ms_test_report("keyval");
}
