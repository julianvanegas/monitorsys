/* Línea de texto de una alerta para el registro del sistema. Los campos no
 * confiables (host, usuario, comando) se escapan. */
#ifndef MS_CORE_ALERT_FORMAT_H
#define MS_CORE_ALERT_FORMAT_H

#include <stddef.h>

#include "core/monitoring/alert.h"

#define MS_ALERT_LINE_MAX 2048

/* Una línea clave=valor, apta para syslog. Siempre termina en NUL. */
void ms_alert_format_line(const ms_alert *alert, char *buf, size_t size);

#endif
