#include "core/config/config_values.h"

#include <string.h>

#include "core/base/str.h"
#include "core/config/keyval.h"

#define MAX_INTERVAL_SEC 3600
#define MAX_COOLDOWN_SEC 604800 /* una semana */
#define MAX_HYSTERESIS_PCT 99.0
#define MAX_CPU_PCT 100000.0 /* 1000 núcleos */
#define MAX_SUSTAIN_SEC 86400
#define MAX_MEM_MB 16777216ULL       /* 16 TiB */
#define MAX_CPUTIME_SEC 315360000ULL /* diez años */

typedef bool (*apply_fn)(ms_config *cfg, const ms_kv *kv, ms_error *err);

/* ---- Funcionamiento del monitor --------------------------------------------- */

static bool apply_interval(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    uint64_t v;
    if (!ms_kv_uint(kv, 1, MAX_INTERVAL_SEC, &v, err)) {
        return false;
    }
    cfg->interval_sec = (uint32_t)v;
    return true;
}

static bool apply_cooldown(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    uint64_t v;
    if (!ms_kv_uint(kv, 0, MAX_COOLDOWN_SEC, &v, err)) {
        return false;
    }
    cfg->cooldown_sec = (uint32_t)v;
    return true;
}

static bool apply_hysteresis(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    return ms_kv_decimal(kv, 0.0, MAX_HYSTERESIS_PCT, false, &cfg->hysteresis_pct, err);
}

static bool channel_bit(const char *item, size_t len, uint32_t *bit) {
    if (len == 6 && memcmp(item, "syslog", 6) == 0) {
        *bit = MS_CHANNEL_SYSLOG;
    } else if (len == 5 && memcmp(item, "email", 5) == 0) {
        *bit = MS_CHANNEL_EMAIL;
    } else {
        return false;
    }
    return true;
}

static bool apply_channels(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    const char *cursor = kv->value;
    const char *item;
    size_t len;
    uint32_t channels = MS_CHANNEL_SYSLOG; /* syslog nunca se puede desactivar */
    while (ms_split_next(&cursor, &item, &len)) {
        uint32_t bit;
        if (!channel_bit(item, len, &bit)) {
            ms_error_set(err, kv->line,
                         "'canales': canal desconocido '%.*s' (valores válidos: syslog, email)",
                         (int)len, item);
            return false;
        }
        channels |= bit;
    }
    cfg->channels = channels;
    return true;
}

/* La lista se reemplaza entera. */
static bool apply_exclude(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    cfg->exclude.count = 0;
    if (kv->value[0] == '\0') {
        return true;
    }
    const char *cursor = kv->value;
    const char *item;
    size_t len;
    while (ms_split_next(&cursor, &item, &len)) {
        if (len == 0 || len >= MS_NAME_MAX) {
            ms_error_set(err, kv->line,
                         "'excluir': cada nombre debe tener entre 1 y %d caracteres",
                         MS_NAME_MAX - 1);
            return false;
        }
        if (!ms_name_list_add(&cfg->exclude, item, len)) {
            ms_error_set(err, kv->line, "memoria insuficiente");
            return false;
        }
    }
    return true;
}

/* ---- Umbrales ---------------------------------------------------------------- */

/* Un umbral a 0 deja de vigilarse. Devuelve true si el valor era 0. */
static bool disabled(ms_config *cfg, const ms_kv *kv, ms_limit_field field) {
    if (strcmp(kv->value, "0") != 0) {
        return false;
    }
    cfg->limits.set &= ~MS_LIMIT_BIT(field);
    return true;
}

static bool apply_cpu_pct(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    if (disabled(cfg, kv, MS_LIMIT_CPU_PCT)) {
        return true;
    }
    if (!ms_kv_decimal(kv, 0.0, MAX_CPU_PCT, true, &cfg->limits.cpu_pct, err)) {
        return false;
    }
    cfg->limits.set |= MS_LIMIT_BIT(MS_LIMIT_CPU_PCT);
    return true;
}

/* Umbral entero en [min, max] multiplicado por `unit` (ns por segundo, bytes por MB). */
static bool apply_scaled(ms_config *cfg, const ms_kv *kv, uint64_t min, uint64_t max,
                         uint64_t unit, uint64_t *target, ms_limit_field field, ms_error *err) {
    uint64_t v;
    if (!ms_kv_uint(kv, min, max, &v, err)) {
        return false;
    }
    *target = v * unit;
    cfg->limits.set |= MS_LIMIT_BIT(field);
    return true;
}

static bool apply_sustain(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    return apply_scaled(cfg, kv, 0, MAX_SUSTAIN_SEC, MS_NS_PER_SEC,
                        &cfg->limits.cpu_sustain_ns, MS_LIMIT_CPU_SUSTAIN, err);
}

static bool apply_mem(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    if (disabled(cfg, kv, MS_LIMIT_MEM)) {
        return true;
    }
    return apply_scaled(cfg, kv, 1, MAX_MEM_MB, MS_BYTES_PER_MB, &cfg->limits.mem_bytes,
                        MS_LIMIT_MEM, err);
}

static bool apply_cputime(ms_config *cfg, const ms_kv *kv, ms_error *err) {
    if (disabled(cfg, kv, MS_LIMIT_CPUTIME)) {
        return true;
    }
    return apply_scaled(cfg, kv, 1, MAX_CPUTIME_SEC, MS_NS_PER_SEC, &cfg->limits.cputime_ns,
                        MS_LIMIT_CPUTIME, err);
}

/* ---- Tabla de claves ----------------------------------------------------------- */

static const struct {
    const char *key;
    apply_fn apply;
} KEYS[] = {
    {"intervalo_seg", apply_interval},
    {"cooldown_seg", apply_cooldown},
    {"histeresis_pct", apply_hysteresis},
    {"canales", apply_channels},
    {"excluir", apply_exclude},
    {"cpu_pct_max", apply_cpu_pct},
    {"cpu_sostenido_seg", apply_sustain},
    {"mem_mb_max", apply_mem},
    {"cputime_max_seg", apply_cputime},
};

#define KEY_COUNT (sizeof KEYS / sizeof KEYS[0])

static int find_key(const char *key) {
    for (size_t i = 0; i < KEY_COUNT; i++) {
        if (strcmp(KEYS[i].key, key) == 0) {
            return (int)i;
        }
    }
    return -1;
}

static void unknown_key(const char *key, int line, ms_error *err) {
    if (strncmp(key, "usuario.", 8) == 0 || strncmp(key, "programa.", 9) == 0) {
        ms_error_set(err, line, "'%.60s': no hay reglas por usuario ni por programa; los "
                     "umbrales valen para todos los procesos", key);
        return;
    }
    ms_error_set(err, line, "clave desconocida '%.60s' (válidas: intervalo_seg, cooldown_seg, "
                 "histeresis_pct, canales, excluir, cpu_pct_max, cpu_sostenido_seg, mem_mb_max, "
                 "cputime_max_seg)", key);
}

bool ms_config_apply(ms_config *cfg, uint32_t *seen, const char *key, const char *value, int line,
                     ms_error *err) {
    int i = find_key(key);
    if (i < 0) {
        unknown_key(key, line, err);
        return false;
    }
    if (seen != NULL && (*seen & (1u << i))) {
        ms_error_set(err, line, "clave '%s' repetida", key);
        return false;
    }
    ms_kv kv = {.line = line, .key = key, .value = value};
    if (!KEYS[i].apply(cfg, &kv, err)) {
        return false;
    }
    if (seen != NULL) {
        *seen |= 1u << i;
    }
    return true;
}
