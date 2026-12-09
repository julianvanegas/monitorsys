#include "core/config/keyval.h"

#include <string.h>

#include "core/base/str.h"
#include "core/base/strbuf.h" /* ms_secure_zero */

static bool is_key_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '_';
}

static bool has_control(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char u = (unsigned char)s[i];
        if ((u < 0x20 && u != '\t') || u == 0x7f) {
            return true;
        }
    }
    return false;
}

/* Recorta espacios y termina en NUL; devuelve el inicio. */
static char *trim(char *begin, char *end) {
    while (end > begin && ms_is_space(end[-1])) {
        end--;
    }
    *end = '\0';
    while (ms_is_space(*begin)) {
        begin++;
    }
    return begin;
}

/* Interpreta una línea ya recortada y no vacía. */
static bool parse_line(char *line, size_t n, ms_kv *kv, ms_error *err) {
    if (has_control(line, n)) {
        ms_error_set(err, kv->line, "la línea contiene caracteres de control");
        return false;
    }
    if (line[0] == '[') {
        if (line[n - 1] != ']') {
            ms_error_set(err, kv->line, "falta ']' al final de la cabecera");
            return false;
        }
        kv->key = trim(line + 1, line + n - 1);
        kv->value = NULL;
        return true;
    }
    char *eq = memchr(line, '=', n);
    if (eq == NULL) {
        ms_error_set(err, kv->line, "se esperaba 'clave = valor'");
        return false;
    }
    kv->value = trim(eq + 1, line + n);
    kv->key = trim(line, eq);
    if (kv->key[0] == '\0') {
        ms_error_set(err, kv->line, "falta la clave antes de '='");
        return false;
    }
    for (const char *p = kv->key; *p; p++) {
        if (!is_key_char(*p)) {
            ms_error_set(err, kv->line, "la clave '%.60s' contiene caracteres no válidos",
                         kv->key);
            return false;
        }
    }
    return true;
}

bool ms_kv_parse(const char *text, size_t len, ms_kv_handler handler, void *user, ms_error *err) {
    char buf[MS_KV_LINE_MAX];
    size_t pos = 0;
    int lineno = 0;
    while (pos < len) {
        size_t start = pos;
        const char *nl = memchr(text + start, '\n', len - start);
        size_t n = nl != NULL ? (size_t)(nl - (text + start)) : len - start;
        pos = start + n + 1;
        lineno++;
        if (n >= sizeof buf) {
            ms_error_set(err, lineno, "línea demasiado larga (máximo %d caracteres)",
                         MS_KV_LINE_MAX - 1);
            return false;
        }
        if (memchr(text + start, '\0', n) != NULL) {
            ms_error_set(err, lineno, "la línea contiene un carácter nulo");
            return false;
        }
        memcpy(buf, text + start, n);
        char *line = trim(buf, buf + n); /* quita también el '\r' de los finales CRLF */
        size_t used = strlen(line);
        ms_kv kv = {.line = lineno};
        bool ok = used == 0 || (parse_line(line, used, &kv, err) && handler(user, &kv, err));
        ms_secure_zero(buf, sizeof buf); /* la línea puede contener una contraseña */
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool ms_kv_uint(const ms_kv *kv, uint64_t min, uint64_t max, uint64_t *out, ms_error *err) {
    uint64_t value;
    if (!ms_parse_u64(kv->value, &value) || value < min || value > max) {
        ms_error_set(err, kv->line, "'%s' = '%.40s': debe ser un entero entre %llu y %llu",
                     kv->key, kv->value, (unsigned long long)min, (unsigned long long)max);
        return false;
    }
    *out = value;
    return true;
}

bool ms_kv_decimal(const ms_kv *kv, double min, double max, bool min_exclusive, double *out,
                   ms_error *err) {
    double value;
    if (ms_parse_decimal(kv->value, &value) && value <= max &&
        (min_exclusive ? value > min : value >= min)) {
        *out = value;
        return true;
    }
    ms_error_set(err, kv->line, "'%s' = '%.40s': debe ser un número %s %g %s %g", kv->key,
                 kv->value, min_exclusive ? "mayor que" : "entre", min,
                 min_exclusive ? "y hasta" : "y", max);
    return false;
}
