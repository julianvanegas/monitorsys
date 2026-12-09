#include "core/base/str.h"

#include <string.h>

#define MS_DECIMAL_MAX_INT_DIGITS 15
#define MS_DECIMAL_MAX_FRAC_DIGITS 9

size_t ms_strlcpy(char *dst, const char *src, size_t size) {
    size_t len = strlen(src);
    ms_strlcpy_n(dst, size, src, len);
    return len;
}

void ms_strlcpy_n(char *dst, size_t size, const char *src, size_t len) {
    if (size == 0) {
        return;
    }
    size_t n = len < size - 1 ? len : size - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

bool ms_is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

void ms_trim_span(const char **begin, const char **end) {
    while (*begin < *end && ms_is_space(**begin)) {
        (*begin)++;
    }
    while (*end > *begin && ms_is_space((*end)[-1])) {
        (*end)--;
    }
}

static bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

bool ms_parse_u64(const char *text, uint64_t *out) {
    return ms_parse_u64_n(text, strlen(text), out);
}

bool ms_parse_u64_n(const char *text, size_t len, uint64_t *out) {
    if (len == 0) {
        return false;
    }
    uint64_t value = 0;
    for (size_t i = 0; i < len; i++) {
        if (!is_digit(text[i])) {
            return false;
        }
        uint64_t digit = (uint64_t)(text[i] - '0');
        if (value > (UINT64_MAX - digit) / 10) {
            return false;
        }
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

bool ms_parse_decimal(const char *text, double *out) {
    double value = 0.0;
    size_t int_digits = 0;
    for (; is_digit(*text); text++, int_digits++) {
        if (int_digits >= MS_DECIMAL_MAX_INT_DIGITS) {
            return false;
        }
        value = value * 10.0 + (double)(*text - '0');
    }
    if (int_digits == 0) {
        return false;
    }
    if (*text == '.') {
        text++;
        size_t frac_digits = 0;
        double scale = 0.1;
        for (; is_digit(*text); text++, frac_digits++) {
            if (frac_digits >= MS_DECIMAL_MAX_FRAC_DIGITS) {
                return false;
            }
            value += (double)(*text - '0') * scale;
            scale /= 10.0;
        }
        if (frac_digits == 0) {
            return false;
        }
    }
    if (*text != '\0') {
        return false;
    }
    *out = value;
    return true;
}

bool ms_split_next(const char **cursor, const char **item, size_t *len) {
    const char *start = *cursor;
    if (start == NULL) {
        return false;
    }
    const char *comma = strchr(start, ',');
    const char *begin = start;
    const char *end = comma != NULL ? comma : start + strlen(start);
    ms_trim_span(&begin, &end);
    *item = begin;
    *len = (size_t)(end - begin);
    *cursor = comma != NULL ? comma + 1 : NULL;
    return true;
}
