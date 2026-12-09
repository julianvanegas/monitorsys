/* Pantalla real de la TUI con ncurses (biblioteca permitida para la interfaz). */
#ifndef MS_TUI_CURSES_SCREEN_H
#define MS_TUI_CURSES_SCREEN_H

#include <stdbool.h>

#include "apps/monitorsys/screen.h"

/* Prepara la terminal (modo raw: Ctrl-C llega como tecla y se sale limpiamente). */
bool ms_curses_screen_open(ms_screen *screen);
/* Devuelve la terminal a su estado normal. */
void ms_curses_screen_close(ms_screen *screen);

#endif
