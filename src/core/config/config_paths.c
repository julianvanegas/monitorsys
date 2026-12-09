#include "core/config/config_paths.h"

#include <stdio.h>

#include "core/contract/platform.h"

bool ms_config_paths_resolve(const char *dir, ms_config_paths *out, ms_error *err) {
    if (dir == NULL) {
        dir = ms_env_config_dir();
    }
    int a = snprintf(out->conf, sizeof out->conf, "%s/monitorsys.conf", dir);
    int b = snprintf(out->smtp, sizeof out->smtp, "%s/smtp.conf", dir);
    if (a < 0 || (size_t)a >= sizeof out->conf || b < 0 || (size_t)b >= sizeof out->smtp) {
        ms_error_set(err, 0, "ruta de configuración demasiado larga: '%.100s'", dir);
        return false;
    }
    return true;
}
