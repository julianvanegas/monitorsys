#include "core/config/config_write.h"

#include <stdio.h>
#include <string.h>

#define DECIMAL_MAX 48

void ms_format_decimal(double value, char *buf, size_t size) {
    snprintf(buf, size, "%.9f", value);
    char *dot = strchr(buf, '.');
    if (dot == NULL) {
        return;
    }
    char *end = buf + strlen(buf) - 1;
    while (end > dot && *end == '0') {
        *end-- = '\0';
    }
    if (end == dot) {
        *dot = '\0';
    }
}

static void write_list(ms_strbuf *out, const char *key, const ms_name_list *list) {
    if (list->count == 0) {
        return;
    }
    ms_strbuf_printf(out, "%-17s = ", key);
    for (size_t i = 0; i < list->count; i++) {
        ms_strbuf_printf(out, "%s%s", i > 0 ? ", " : "", list->items[i]);
    }
    ms_strbuf_puts(out, "\n");
}

static void write_behaviour(const ms_config *cfg, ms_strbuf *out) {
    char hyst[DECIMAL_MAX];
    ms_format_decimal(cfg->hysteresis_pct, hyst, sizeof hyst);
    ms_strbuf_printf(out, "%-17s = %u\n%-17s = %u\n%-17s = %s\n%-17s = syslog%s\n",
                     "intervalo_seg", cfg->interval_sec, "cooldown_seg", cfg->cooldown_sec,
                     "histeresis_pct", hyst, "canales",
                     (cfg->channels & MS_CHANNEL_EMAIL) ? ", email" : "");
    write_list(out, "excluir", &cfg->exclude);
}

static void write_limits(const ms_limits *l, ms_strbuf *out) {
    if (l->set & MS_LIMIT_BIT(MS_LIMIT_CPU_PCT)) {
        char pct[DECIMAL_MAX];
        ms_format_decimal(l->cpu_pct, pct, sizeof pct);
        ms_strbuf_printf(out, "%-17s = %s\n", "cpu_pct_max", pct);
    }
    if (l->set & MS_LIMIT_BIT(MS_LIMIT_CPU_SUSTAIN)) {
        ms_strbuf_printf(out, "%-17s = %llu\n", "cpu_sostenido_seg",
                         (unsigned long long)(l->cpu_sustain_ns / MS_NS_PER_SEC));
    }
    if (l->set & MS_LIMIT_BIT(MS_LIMIT_MEM)) {
        ms_strbuf_printf(out, "%-17s = %llu\n", "mem_mb_max",
                         (unsigned long long)(l->mem_bytes / MS_BYTES_PER_MB));
    }
    if (l->set & MS_LIMIT_BIT(MS_LIMIT_CPUTIME)) {
        ms_strbuf_printf(out, "%-17s = %llu\n", "cputime_max_seg",
                         (unsigned long long)(l->cputime_ns / MS_NS_PER_SEC));
    }
}

bool ms_config_serialize(const ms_config *cfg, ms_strbuf *out) {
    write_behaviour(cfg, out);
    write_limits(&cfg->limits, out);
    return !out->failed;
}
