#include "core/contract/proc_list.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"

void ms_proc_list_init(ms_proc_list *list) {
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

void ms_proc_list_clear(ms_proc_list *list) {
    list->count = 0;
}

ms_proc_sample *ms_proc_list_push(ms_proc_list *list) {
    void *items = ms_buf_grow(list->items, &list->cap, list->count + 1, sizeof *list->items);
    if (items == NULL) {
        return NULL;
    }
    list->items = items;
    ms_proc_sample *sample = &list->items[list->count++];
    memset(sample, 0, sizeof *sample);
    return sample;
}

void ms_proc_list_free(ms_proc_list *list) {
    free(list->items);
    ms_proc_list_init(list);
}
