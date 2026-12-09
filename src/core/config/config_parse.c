#include "core/config/config_parse.h"

#include <stdlib.h>
#include <string.h>

#include "core/config/config_values.h"
#include "core/config/keyval.h"

typedef struct {
    ms_config *cfg;
    uint32_t seen; /* claves ya leídas, para detectar repeticiones */
} parse_state;

/*
 * El archivo es una lista de claves. Se aceptan (y se ignoran) las cabeceras
 * [general] y [global], para que un archivo escrito con secciones siga siendo
 * válido.
 */
static bool on_section(const ms_kv *kv, ms_error *err) {
    const char *name = kv->key;
    if (strcmp(name, "general") == 0 || strcmp(name, "global") == 0) {
        return true;
    }
    if (strncmp(name, "usuario.", 8) == 0 || strncmp(name, "programa.", 9) == 0) {
        ms_error_set(err, kv->line,
                     "[%s]: no hay reglas por usuario ni por programa; los umbrales valen "
                     "para todos los procesos",
                     name);
        return false;
    }
    ms_error_set(err, kv->line, "sección desconocida [%s] (el archivo no necesita secciones)",
                 name);
    return false;
}

static bool on_event(void *user, const ms_kv *kv, ms_error *err) {
    parse_state *st = user;
    if (kv->value == NULL) {
        return on_section(kv, err);
    }
    return ms_config_apply(st->cfg, &st->seen, kv->key, kv->value, kv->line, err);
}

bool ms_config_parse(const char *text, size_t len, ms_config *out, ms_error *err) {
    ms_config_init(out);
    parse_state st = {.cfg = out, .seen = 0};
    if (!ms_kv_parse(text, len, on_event, &st, err)) {
        ms_config_free(out);
        return false;
    }
    return true;
}

bool ms_config_load(const char *path, ms_config *out, ms_error *err) {
    char *text = NULL;
    size_t len = 0;
    ms_config_init(out);
    if (!ms_file_read(path, MS_CONFIG_FILE_MAX, &text, &len, err)) {
        return false;
    }
    bool ok = ms_config_parse(text, len, out, err);
    free(text);
    return ok;
}
