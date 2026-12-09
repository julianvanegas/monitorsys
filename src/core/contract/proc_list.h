/* Lista ampliable de muestras de procesos, reutilizada entre ciclos para no reasignar memoria. */
#ifndef MS_CORE_PROC_LIST_H
#define MS_CORE_PROC_LIST_H

#include "core/contract/types.h"

typedef struct {
    ms_proc_sample *items;
    size_t count;
    size_t cap;
} ms_proc_list;

void ms_proc_list_init(ms_proc_list *list);

/* Olvida los elementos pero conserva la capacidad reservada. */
void ms_proc_list_clear(ms_proc_list *list);

/* Añade una muestra a cero y la devuelve, o NULL si falta memoria. */
ms_proc_sample *ms_proc_list_push(ms_proc_list *list);

void ms_proc_list_free(ms_proc_list *list);

#endif
