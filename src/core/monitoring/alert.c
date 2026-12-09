#include "core/monitoring/alert.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"

void ms_alert_list_init(ms_alert_list *list) {
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

void ms_alert_list_clear(ms_alert_list *list) {
    list->count = 0;
}

ms_alert *ms_alert_list_push(ms_alert_list *list) {
    void *items = ms_buf_grow(list->items, &list->cap, list->count + 1, sizeof *list->items);
    if (items == NULL) {
        return NULL;
    }
    list->items = items;
    ms_alert *alert = &list->items[list->count++];
    memset(alert, 0, sizeof *alert);
    return alert;
}

void ms_alert_list_free(ms_alert_list *list) {
    free(list->items);
    ms_alert_list_init(list);
}
