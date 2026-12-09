/* Índice hash de direccionamiento abierto: de clave de proceso a posición en un arreglo. */
#ifndef MS_CORE_PIDMAP_H
#define MS_CORE_PIDMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/contract/types.h"

typedef struct {
    ms_proc_key key;
    uint32_t value;
    bool used;
} ms_pidmap_slot;

typedef struct {
    ms_pidmap_slot *slots;
    size_t cap; /* potencia de dos */
    size_t count;
} ms_pidmap;

void ms_pidmap_init(ms_pidmap *map);
void ms_pidmap_free(ms_pidmap *map);

/* Vacía el mapa y reserva espacio para `expected` claves. */
bool ms_pidmap_reset(ms_pidmap *map, size_t expected);

/* Inserta o reemplaza. Falla si el mapa está lleno (más claves de las previstas). */
bool ms_pidmap_put(ms_pidmap *map, ms_proc_key key, uint32_t value);

bool ms_pidmap_get(const ms_pidmap *map, ms_proc_key key, uint32_t *value);

#endif
