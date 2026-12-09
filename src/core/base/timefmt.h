/* Formato de marcas de tiempo independiente del sistema operativo. */
#ifndef MS_CORE_TIMEFMT_H
#define MS_CORE_TIMEFMT_H

#include <stddef.h>
#include <stdint.h>

#define MS_TIME_STR_MAX 32

/* Formatea segundos desde la época Unix como ISO 8601 UTC: 2026-12-09T10:00:00Z. */
void ms_format_utc(int64_t epoch_s, char *buf, size_t size);

/* Formato de la cabecera Date de un correo (RFC 5322), en UTC:
 * "Wed, 09 Dec 2026 10:00:00 +0000". */
void ms_format_rfc5322(int64_t epoch_s, char *buf, size_t size);

#endif
