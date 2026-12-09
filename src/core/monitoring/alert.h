/* Una violación de umbral, autocontenida para que los canales sobrevivan a la configuración. */
#ifndef MS_CORE_ALERT_H
#define MS_CORE_ALERT_H

#include <stddef.h>
#include <stdint.h>

#include "core/config/config.h"
#include "core/contract/types.h"
#include "core/monitoring/metric.h"

typedef struct {
    int64_t wall_time_s;
    char host[MS_HOST_MAX];
    int32_t pid;
    char user[MS_USER_MAX];
    char command[MS_CMDLINE_MAX];
    ms_metric metric;
    double value; /* unidades del core: %, bytes, ns */
    double limit;
} ms_alert;

typedef struct {
    ms_alert *items;
    size_t count;
    size_t cap;
} ms_alert_list;

void ms_alert_list_init(ms_alert_list *list);
void ms_alert_list_clear(ms_alert_list *list);
/* Añade una alerta a cero, o devuelve NULL si falta memoria. */
ms_alert *ms_alert_list_push(ms_alert_list *list);
void ms_alert_list_free(ms_alert_list *list);

#endif
