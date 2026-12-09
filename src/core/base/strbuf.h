/* Cadena dinámica para construir textos (archivos de configuración, correos). */
#ifndef MS_CORE_STRBUF_H
#define MS_CORE_STRBUF_H

#include <stdbool.h>
#include <stddef.h>

#include "core/base/compiler.h"

typedef struct {
    char *data; /* siempre terminada en NUL si no es NULL */
    size_t len;
    size_t cap;
    bool failed; /* se quedó sin memoria; las siguientes operaciones no hacen nada */
} ms_strbuf;

void ms_strbuf_init(ms_strbuf *sb);
void ms_strbuf_free(ms_strbuf *sb);
/* Borra el contenido antes de liberarlo (para textos con contraseñas). */
void ms_strbuf_wipe_free(ms_strbuf *sb);

bool ms_strbuf_append(ms_strbuf *sb, const char *text, size_t len);
bool ms_strbuf_puts(ms_strbuf *sb, const char *text);
bool ms_strbuf_printf(ms_strbuf *sb, const char *fmt, ...) MS_PRINTF(2, 3);

/* Escritura que no se puede optimizar fuera, para borrar secretos de memoria. */
void ms_secure_zero(void *ptr, size_t len);

#endif
