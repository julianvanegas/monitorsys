/* Rutas de monitorsys.conf y smtp.conf, comunes a los tres binarios. */
#ifndef MS_CORE_CONFIG_PATHS_H
#define MS_CORE_CONFIG_PATHS_H

#include <stdbool.h>

#include "core/base/error.h"

#define MS_PATH_MAX 512

typedef struct {
    char conf[MS_PATH_MAX]; /* <dir>/monitorsys.conf */
    char smtp[MS_PATH_MAX]; /* <dir>/smtp.conf */
} ms_config_paths;

/* Con dir NULL usa el directorio de la plataforma (/etc/monitorsys en Linux). */
bool ms_config_paths_resolve(const char *dir, ms_config_paths *out, ms_error *err);

#endif
