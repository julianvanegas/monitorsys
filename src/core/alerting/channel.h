/*
 * Interfaz de canal de notificación. Añadir un canal (correo, webhook, wall...)
 * consiste en implementar esta estructura; el evaluador y el recolector no
 * cambian. Un canal recibe todas las alertas de un ciclo a la vez para poder
 * agruparlas.
 */
#ifndef MS_CORE_CHANNEL_H
#define MS_CORE_CHANNEL_H

#include <stdbool.h>
#include <stddef.h>

#include "core/base/error.h"
#include "core/monitoring/alert.h"

typedef struct {
    const char *name;
    void *ctx;
    /* No debe bloquear el ciclo de vigilancia; los canales lentos encolan. */
    bool (*deliver)(void *ctx, const ms_alert *alerts, size_t count, ms_error *err);
    void (*destroy)(void *ctx); /* puede ser NULL */
} ms_channel;

#endif
