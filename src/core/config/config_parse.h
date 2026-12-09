/* Carga de monitorsys.conf desde texto o desde un archivo. */
#ifndef MS_CORE_CONFIG_PARSE_H
#define MS_CORE_CONFIG_PARSE_H

#include <stdbool.h>
#include <stddef.h>

#include "core/base/error.h"
#include "core/config/config.h"
#include "core/contract/platform.h"

#define MS_CONFIG_FILE_MAX (1024 * 1024)

/* Analiza y valida. Si falla, `out` queda con los valores por defecto y err explica el motivo. */
bool ms_config_parse(const char *text, size_t len, ms_config *out, ms_error *err);

/* Lee `path` con la plataforma (ms_file_read) y luego lo analiza. */
bool ms_config_load(const char *path, ms_config *out, ms_error *err);

#endif
