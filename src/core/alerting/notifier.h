/*
 * Reparte las alertas entre los canales en orden de registro (syslog se
 * registra primero: se escribe antes que cualquier otro canal). Un canal que
 * falla se informa al registro del sistema como ERR y nunca impide que los
 * demás se ejecuten.
 */
#ifndef MS_CORE_NOTIFIER_H
#define MS_CORE_NOTIFIER_H

#include <stdbool.h>
#include <stddef.h>

#include "core/alerting/channel.h"
#include "core/contract/platform.h"
#include "core/monitoring/alert.h"

#define MS_NOTIFIER_MAX_CHANNELS 8

typedef struct {
    ms_channel channels[MS_NOTIFIER_MAX_CHANNELS];
    size_t count;
} ms_notifier;

void ms_notifier_init(ms_notifier *notifier);

/* Toma la propiedad del canal. Devuelve false si la lista está llena. */
bool ms_notifier_add(ms_notifier *notifier, ms_channel channel);

void ms_notifier_dispatch(ms_notifier *notifier, const ms_alert *alerts, size_t count);

/* Destruye todos los canales. */
void ms_notifier_destroy(ms_notifier *notifier);

#endif
