/*
 * Dibujo de la TUI. Disposición:
 *   filas 0-3   cabecera: host, hora, totales del sistema, orden y filtros
 *   fila 4      títulos de las columnas
 *   filas 5..   tabla de procesos (resaltados los que exceden un umbral)
 *   última      barra de teclas, mensaje o el filtro que se está escribiendo
 */
#ifndef MS_TUI_RENDER_H
#define MS_TUI_RENDER_H

#include "apps/monitorsys/screen.h"
#include "apps/monitorsys/tui_state.h"

#define MS_TUI_HEADER_ROWS 5
#define MS_TUI_MIN_ROWS 8
#define MS_TUI_MIN_COLS 60
#define MS_TUI_LINE_MAX 1024

void ms_tui_render(const ms_screen *screen, ms_tui_state *state);

#endif
