/*
 * Las claves de monitorsys.conf, en una sola tabla: cómo se valida y aplica el
 * valor de cada una. La usan el analizador
 * del archivo y monitorsysctl, así que ambos validan exactamente igual.
 */
#ifndef MS_CORE_CONFIG_VALUES_H
#define MS_CORE_CONFIG_VALUES_H

#include <stdbool.h>
#include <stdint.h>

#include "core/base/error.h"
#include "core/config/config.h"

/*
 * Valida y asigna `value` a la clave `key`. Si `seen` no es NULL, falla cuando
 * la clave ya apareció antes (claves repetidas en el archivo). `line` > 0 se
 * añade al mensaje de error. Los errores dicen la clave, el valor y el motivo.
 * En cpu_pct_max, mem_mb_max y cputime_max_seg el valor 0 desactiva el umbral.
 */
bool ms_config_apply(ms_config *cfg, uint32_t *seen, const char *key, const char *value, int line,
                     ms_error *err);

#endif
