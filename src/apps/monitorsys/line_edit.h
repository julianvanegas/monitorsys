/* Editor de una línea para los filtros (usuario y texto) de la TUI. */
#ifndef MS_TUI_LINE_EDIT_H
#define MS_TUI_LINE_EDIT_H

#include <stdbool.h>
#include <stddef.h>

#define MS_LINE_EDIT_MAX 64

typedef enum { MS_EDIT_CONTINUE, MS_EDIT_ACCEPT, MS_EDIT_CANCEL } ms_edit_result;

typedef struct {
    bool active;
    int target; /* qué se está editando; lo interpreta quien lo usa */
    const char *prompt;
    char text[MS_LINE_EDIT_MAX];
    size_t len;
} ms_line_edit;

void ms_line_edit_start(ms_line_edit *edit, int target, const char *prompt, const char *initial);

/* Procesa una tecla: Intro acepta, Esc cancela, Retroceso borra un carácter
 * (completo, aunque sea UTF-8) y el resto de caracteres se añaden. */
ms_edit_result ms_line_edit_key(ms_line_edit *edit, int key);

#endif
