#include "core/config/config.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"
#include "core/base/str.h"

#define MS_DEFAULT_INTERVAL_SEC 2
#define MS_DEFAULT_COOLDOWN_SEC 600
#define MS_DEFAULT_HYSTERESIS_PCT 10.0

void ms_config_init(ms_config *cfg) {
    memset(cfg, 0, sizeof *cfg);
    cfg->interval_sec = MS_DEFAULT_INTERVAL_SEC;
    cfg->cooldown_sec = MS_DEFAULT_COOLDOWN_SEC;
    cfg->hysteresis_pct = MS_DEFAULT_HYSTERESIS_PCT;
    cfg->channels = MS_CHANNEL_SYSLOG;
}

void ms_config_free(ms_config *cfg) {
    free(cfg->exclude.items);
    ms_config_init(cfg);
}

bool ms_name_list_add(ms_name_list *list, const char *name, size_t len) {
    void *items = ms_buf_grow(list->items, &list->cap, list->count + 1, sizeof *list->items);
    if (items == NULL) {
        return false;
    }
    list->items = items;
    ms_strlcpy_n(list->items[list->count++], MS_NAME_MAX, name, len);
    return true;
}

bool ms_name_list_contains(const ms_name_list *list, const char *name) {
    for (size_t i = 0; i < list->count; i++) {
        if (strcmp(list->items[i], name) == 0) {
            return true;
        }
    }
    return false;
}
