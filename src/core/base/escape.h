/* Escapado de texto no confiable (nombres y comandos de procesos) para registros y correos. */
#ifndef MS_CORE_ESCAPE_H
#define MS_CORE_ESCAPE_H

#include <stddef.h>

/* Copia src escapando '"' y '\\' y sustituyendo los bytes de control por '?'.
 * Siempre termina en NUL; trunca si no cabe. */
void ms_escape_text(const char *src, char *dst, size_t size);

#endif
