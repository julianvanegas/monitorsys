/* Ayuda para hacer crecer arreglos dinámicos. */
#ifndef MS_CORE_BUF_H
#define MS_CORE_BUF_H

#include <stddef.h>

/*
 * Garantiza que un arreglo tenga espacio para `need` elementos de `elem_size`
 * bytes. Devuelve el arreglo (quizá movido) y actualiza *cap, o NULL si hay
 * desbordamiento o falta memoria; en ese caso el arreglo original queda intacto.
 */
void *ms_buf_grow(void *data, size_t *cap, size_t need, size_t elem_size);

#endif
