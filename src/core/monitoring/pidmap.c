#include "core/monitoring/pidmap.h"

#include <stdlib.h>
#include <string.h>

#define MS_PIDMAP_MIN_CAP 16

static uint64_t hash_key(ms_proc_key key) {
    uint64_t x = (uint64_t)(uint32_t)key.pid ^ (key.start_ns * 0x9E3779B97F4A7C15ULL);
    x ^= x >> 30;
    x *= 0xBF58476D1CE4E5B9ULL;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBULL;
    x ^= x >> 31;
    return x;
}

void ms_pidmap_init(ms_pidmap *map) {
    map->slots = NULL;
    map->cap = 0;
    map->count = 0;
}

void ms_pidmap_free(ms_pidmap *map) {
    free(map->slots);
    ms_pidmap_init(map);
}

bool ms_pidmap_reset(ms_pidmap *map, size_t expected) {
    if (expected > SIZE_MAX / 4) {
        return false;
    }
    size_t need = MS_PIDMAP_MIN_CAP;
    while (need < expected * 2) {
        need *= 2;
    }
    if (need > map->cap) {
        ms_pidmap_slot *slots = calloc(need, sizeof *slots);
        if (slots == NULL) {
            return false;
        }
        free(map->slots);
        map->slots = slots;
        map->cap = need;
    } else {
        memset(map->slots, 0, map->cap * sizeof *map->slots);
    }
    map->count = 0;
    return true;
}

static size_t find_slot(const ms_pidmap *map, ms_proc_key key) {
    size_t mask = map->cap - 1;
    size_t i = (size_t)hash_key(key) & mask;
    while (map->slots[i].used && !ms_proc_key_equal(map->slots[i].key, key)) {
        i = (i + 1) & mask;
    }
    return i;
}

bool ms_pidmap_put(ms_pidmap *map, ms_proc_key key, uint32_t value) {
    if (map->cap == 0) {
        return false;
    }
    size_t i = find_slot(map, key);
    if (!map->slots[i].used) {
        if (map->count + 1 >= map->cap) {
            return false; /* deja un hueco libre para que las búsquedas terminen */
        }
        map->slots[i].used = true;
        map->slots[i].key = key;
        map->count++;
    }
    map->slots[i].value = value;
    return true;
}

bool ms_pidmap_get(const ms_pidmap *map, ms_proc_key key, uint32_t *value) {
    if (map->cap == 0) {
        return false;
    }
    size_t i = find_slot(map, key);
    if (!map->slots[i].used) {
        return false;
    }
    *value = map->slots[i].value;
    return true;
}
