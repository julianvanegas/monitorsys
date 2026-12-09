/* Doble de prueba: un canal que guarda cada alerta que recibe. */
#ifndef MS_TEST_RECORDING_CHANNEL_H
#define MS_TEST_RECORDING_CHANNEL_H

#include <stdbool.h>

#include "core/alerting/channel.h"
#include "core/monitoring/alert.h"

typedef struct {
    ms_alert_list received;
    size_t deliveries; /* llamadas a deliver() (una por ciclo con alertas) */
    bool fail;         /* si es true, deliver() informa un error */
    size_t last_order; /* número de orden global de su última entrega (1, 2, ...) */
} recording_channel;

void recording_channel_init(recording_channel *rec);
void recording_channel_free(recording_channel *rec);

/* Vista de canal de `rec`; el notificador no debe destruir rec. */
ms_channel recording_channel_as_channel(recording_channel *rec, const char *name);

#endif
