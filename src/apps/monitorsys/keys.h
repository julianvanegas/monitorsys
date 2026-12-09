/* Traducción de teclas a cambios del estado de la TUI (sin dibujar nada). */
#ifndef MS_TUI_KEYS_H
#define MS_TUI_KEYS_H

#include "apps/monitorsys/tui_state.h"

typedef enum {
    MS_TUI_CONTINUE, /* redibujar y seguir */
    MS_TUI_QUIT,
    MS_TUI_RELOAD, /* volver a leer los umbrales */
} ms_tui_action;

#define MS_KEY_CTRL_C 3

ms_tui_action ms_tui_handle_key(ms_tui_state *state, int key);

#endif
