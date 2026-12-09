/*
 * Escritura de monitorsys.conf a partir del modelo en memoria. El resultado es
 * canónico (una clave por línea, sin secciones ni comentarios, en orden fijo) y
 * vuelve a leerse con el mismo analizador que usa el daemon.
 */
#ifndef MS_CORE_CONFIG_WRITE_H
#define MS_CORE_CONFIG_WRITE_H

#include <stdbool.h>

#include "core/base/strbuf.h"
#include "core/config/config.h"

bool ms_config_serialize(const ms_config *cfg, ms_strbuf *out);

/* Decimal sin exponente ni ceros sobrantes ("80", "12.5"), legible por ms_parse_decimal. */
void ms_format_decimal(double value, char *buf, size_t size);

#endif
