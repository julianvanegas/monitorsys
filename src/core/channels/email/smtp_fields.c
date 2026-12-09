/* Validación campo a campo de smtp.conf (guiada por una tabla de campos). */
#include <string.h>

#include "core/base/str.h"
#include "core/channels/email/smtp_config.h"
#include "core/config/keyval.h" /* ms_kv_uint */

#define MAX_HOST_LEN 253
#define MAX_LOCAL_PART 64

static bool is_alnum(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

static bool valid_host(const char *host, size_t len) {
    if (len == 0 || len > MAX_HOST_LEN || host[0] == '.' || host[0] == '-' ||
        host[len - 1] == '.' || host[len - 1] == '-') {
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        if (!is_alnum(host[i]) && host[i] != '.' && host[i] != '-') {
            return false;
        }
    }
    return true;
}

/* Dirección simple usuario@dominio, sin espacios ni caracteres que permitan
 * inyectar cabeceras o destinatarios. */
static bool valid_address(const char *addr, size_t len) {
    const char *at = memchr(addr, '@', len);
    if (at == NULL || len >= MS_SMTP_ADDR_MAX || memchr(at + 1, '@', len - (size_t)(at - addr) - 1)) {
        return false;
    }
    size_t local = (size_t)(at - addr);
    if (local == 0 || local > MAX_LOCAL_PART) {
        return false;
    }
    for (size_t i = 0; i < local; i++) {
        unsigned char c = (unsigned char)addr[i];
        if (c <= ' ' || c >= 0x7f || strchr("<>()[],;:\"\\", (int)c) != NULL) {
            return false;
        }
    }
    return valid_host(at + 1, len - local - 1);
}

static bool set_server(ms_smtp_config *s, const char *v, ms_error *err) {
    if (!valid_host(v, strlen(v))) {
        ms_error_set(err, 0, "'servidor' = '%.60s': nombre de host no válido", v);
        return false;
    }
    ms_strlcpy(s->server, v, sizeof s->server);
    return true;
}

static bool set_port(ms_smtp_config *s, const char *v, ms_error *err) {
    ms_kv kv = {.key = "puerto", .value = v};
    uint64_t port;
    if (!ms_kv_uint(&kv, 1, 65535, &port, err)) {
        return false;
    }
    s->port = (uint16_t)port;
    return true;
}

static bool set_tls(ms_smtp_config *s, const char *v, ms_error *err) {
    if (strcmp(v, "smtps") == 0) {
        s->tls = MS_TLS_SMTPS;
    } else if (strcmp(v, "starttls") == 0) {
        s->tls = MS_TLS_STARTTLS;
    } else {
        ms_error_set(err, 0, "'tls' = '%.20s': debe ser smtps o starttls (sin TLS no se envía "
                     "correo)", v);
        return false;
    }
    return true;
}

static bool set_user(ms_smtp_config *s, const char *v, ms_error *err) {
    if (!valid_address(v, strlen(v))) {
        ms_error_set(err, 0, "'usuario' = '%.60s': debe ser una dirección de correo "
                     "(también es el remitente)", v);
        return false;
    }
    ms_strlcpy(s->user, v, sizeof s->user);
    return true;
}

/* El mensaje de error nunca incluye el valor de la contraseña. */
static bool set_password(ms_smtp_config *s, const char *v, ms_error *err) {
    size_t len = strlen(v);
    if (len == 0 || len >= MS_SMTP_PASSWORD_MAX) {
        ms_error_set(err, 0, "'password': debe tener entre 1 y %d caracteres",
                     MS_SMTP_PASSWORD_MAX - 1);
        return false;
    }
    if (ms_is_space(v[0]) || ms_is_space(v[len - 1])) {
        ms_error_set(err, 0, "'password': no puede empezar ni terminar con espacios");
        return false;
    }
    for (size_t i = 0; i < len; i++) {
        if ((unsigned char)v[i] < 0x20 || v[i] == 0x7f) {
            ms_error_set(err, 0, "'password': contiene caracteres de control");
            return false;
        }
    }
    ms_strlcpy(s->password, v, sizeof s->password);
    return true;
}

static bool set_recipients(ms_smtp_config *s, const char *v, ms_error *err) {
    const char *cursor = v;
    const char *item;
    size_t len;
    size_t count = 0;
    char list[MS_SMTP_MAX_RECIPIENTS][MS_SMTP_ADDR_MAX];
    memset(list, 0, sizeof list);
    while (ms_split_next(&cursor, &item, &len)) {
        if (count == MS_SMTP_MAX_RECIPIENTS) {
            ms_error_set(err, 0, "'destino': como máximo %d direcciones", MS_SMTP_MAX_RECIPIENTS);
            return false;
        }
        if (!valid_address(item, len)) {
            ms_error_set(err, 0, "'destino': '%.*s' no es una dirección de correo válida",
                         (int)(len < 60 ? len : 60), item);
            return false;
        }
        ms_strlcpy_n(list[count++], MS_SMTP_ADDR_MAX, item, len);
    }
    memcpy(s->recipients, list, sizeof list);
    s->recipient_count = count;
    return true;
}

static const struct {
    const char *key;
    bool (*apply)(ms_smtp_config *s, const char *v, ms_error *err);
} FIELDS[] = {
    {"servidor", set_server}, {"puerto", set_port},     {"tls", set_tls},
    {"usuario", set_user},    {"password", set_password}, {"destino", set_recipients},
};

#define FIELD_COUNT (sizeof FIELDS / sizeof FIELDS[0])

static int find_field(const char *key) {
    for (size_t i = 0; i < FIELD_COUNT; i++) {
        if (strcmp(FIELDS[i].key, key) == 0) {
            return (int)i;
        }
    }
    return -1;
}

bool ms_smtp_set_field(ms_smtp_config *smtp, const char *key, const char *value,
                       ms_error *err) {
    int i = find_field(key);
    if (i >= 0) {
        return FIELDS[i].apply(smtp, value, err);
    }
    ms_error_set(err, 0, "clave desconocida '%s' en smtp.conf (válidas: servidor, puerto, tls, "
                 "usuario, password, destino)", key);
    return false;
}

bool ms_smtp_check_complete(const ms_smtp_config *smtp, ms_error *err) {
    const char *missing = smtp->server[0] == '\0'     ? "servidor"
                          : smtp->user[0] == '\0'     ? "usuario"
                          : smtp->password[0] == '\0' ? "password"
                          : smtp->recipient_count == 0 ? "destino"
                                                      : NULL;
    if (missing != NULL) {
        ms_error_set(err, 0, "smtp.conf incompleto: falta '%s'", missing);
        return false;
    }
    return true;
}

bool ms_smtp_apply(ms_smtp_config *smtp, uint32_t *seen, const char *key, const char *value,
                   int line, ms_error *err) {
    int i = find_field(key);
    bool ok;
    if (i >= 0 && (*seen & (1u << i))) {
        ms_error_set(err, 0, "clave '%s' repetida en smtp.conf", key);
        ok = false;
    } else {
        ok = (i >= 0 && value[0] == '\0') || ms_smtp_set_field(smtp, key, value, err);
    }
    if (!ok) {
        ms_error_at_line(err, line);
        return false;
    }
    *seen |= 1u << i;
    return true;
}
