/* Arnés de pruebas mínimo: cada archivo de test es un ejecutable independiente para CTest. */
#ifndef MS_TEST_H
#define MS_TEST_H

#include <math.h>
#include <stdio.h>
#include <string.h>

static int ms_test_failures = 0;
static int ms_test_count = 0;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "%s:%d: falló: %s\n", __FILE__, __LINE__, #cond);                      \
            ms_test_failures++;                                                                    \
        }                                                                                          \
    } while (0)

#define CHECK_EQ_INT(actual, expected)                                                             \
    do {                                                                                           \
        long long a_ = (long long)(actual), e_ = (long long)(expected);                            \
        if (a_ != e_) {                                                                            \
            fprintf(stderr, "%s:%d: %s = %lld, se esperaba %lld\n", __FILE__, __LINE__, #actual,   \
                    a_, e_);                                                                       \
            ms_test_failures++;                                                                    \
        }                                                                                          \
    } while (0)

#define CHECK_STR(actual, expected)                                                                \
    do {                                                                                           \
        const char *a_ = (actual), *e_ = (expected);                                               \
        if (a_ == NULL || strcmp(a_, e_) != 0) {                                                   \
            fprintf(stderr, "%s:%d: %s = \"%s\", se esperaba \"%s\"\n", __FILE__, __LINE__,        \
                    #actual, a_ ? a_ : "(null)", e_);                                              \
            ms_test_failures++;                                                                    \
        }                                                                                          \
    } while (0)

#define CHECK_CONTAINS(haystack, needle)                                                           \
    do {                                                                                           \
        const char *h_ = (haystack), *n_ = (needle);                                               \
        if (h_ == NULL || strstr(h_, n_) == NULL) {                                                \
            fprintf(stderr, "%s:%d: \"%s\" no contiene \"%s\"\n", __FILE__, __LINE__,             \
                    h_ ? h_ : "(null)", n_);                                                       \
            ms_test_failures++;                                                                    \
        }                                                                                          \
    } while (0)

#define CHECK_NEAR(actual, expected, eps)                                                          \
    do {                                                                                           \
        double a_ = (actual), e_ = (expected);                                                     \
        if (fabs(a_ - e_) > (eps)) {                                                               \
            fprintf(stderr, "%s:%d: %s = %g, se esperaba %g\n", __FILE__, __LINE__, #actual, a_,  \
                    e_);                                                                           \
            ms_test_failures++;                                                                    \
        }                                                                                          \
    } while (0)

#define RUN_TEST(fn)                                                                               \
    do {                                                                                           \
        ms_test_count++;                                                                           \
        fn();                                                                                      \
    } while (0)

static inline int ms_test_report(const char *suite) {
    fprintf(stderr, "[%s] %d tests, %d comprobaciones fallidas\n", suite, ms_test_count,
            ms_test_failures);
    return ms_test_failures == 0 ? 0 : 1;
}

#endif
