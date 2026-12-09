#include "core/base/buf.h"

#include <stdint.h>
#include <stdlib.h>

#define MS_BUF_MIN_CAP 16

void *ms_buf_grow(void *data, size_t *cap, size_t need, size_t elem_size) {
    if (need <= *cap && data != NULL) {
        return data;
    }
    size_t new_cap = *cap > 0 ? *cap : MS_BUF_MIN_CAP;
    while (new_cap < need) {
        if (new_cap > SIZE_MAX / 2) {
            return NULL;
        }
        new_cap *= 2;
    }
    if (elem_size == 0 || new_cap > SIZE_MAX / elem_size) {
        return NULL;
    }
    void *grown = realloc(data, new_cap * elem_size);
    if (grown == NULL) {
        return NULL;
    }
    *cap = new_cap;
    return grown;
}
