/* Estado completo de la TUI: modelo, edición en curso y mensajes. */
#ifndef MS_TUI_STATE_H
#define MS_TUI_STATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/monitorsys/line_edit.h"
#include "apps/monitorsys/tui_model.h"
#include "core/contract/types.h"

#define MS_TUI_MESSAGE_MAX 800 /* ruta (512) o error (256) más el texto */
#define MS_TUI_PATH_MAX 512

/* Qué filtro se está editando (ms_line_edit.target). */
enum { MS_TUI_EDIT_USER, MS_TUI_EDIT_TEXT };

typedef struct {
    ms_tui_model model;
    ms_line_edit edit;
    char message[MS_TUI_MESSAGE_MAX]; /* aviso en la barra inferior; "" si no hay */
    char host[MS_HOST_MAX];
    char conf_path[MS_TUI_PATH_MAX];
    uint32_t interval_sec;
    int64_t wall_time_s;
    size_t page; /* filas de la tabla que caben; la calcula el dibujo */
} ms_tui_state;

#endif
