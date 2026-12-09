/* Utilidades comunes para leer las opciones de línea de órdenes de los binarios. */
#ifndef MS_CORE_ARGS_H
#define MS_CORE_ARGS_H

#include <stdbool.h>

#include "core/base/error.h"

/* true si `arg` es la forma corta o la larga de una opción (p. ej. "-c", "--config-dir"). */
bool ms_arg_is(const char *arg, const char *short_name, const char *long_name);

/* Valor de la opción argv[*i] (el argumento siguiente); avanza *i. NULL y err si falta. */
const char *ms_arg_value(int argc, char **argv, int *i, ms_error *err);

#endif
