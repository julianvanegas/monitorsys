/*
 * Lector de archivos "clave = valor", uno por línea, y de sus valores
 * numéricos. Estricto: sin comentarios (los archivos de configuración no los
 * llevan), sin caracteres de control y con líneas acotadas. No conoce las
 * claves; solo entrega los pares.
 */
#ifndef MS_CORE_KEYVAL_H
#define MS_CORE_KEYVAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/base/error.h"

#define MS_KV_LINE_MAX 1024

typedef struct {
    int line;
    const char *key;   /* en una cabecera "[nombre]", el nombre */
    const char *value; /* sin espacios en los extremos, puede ser ""; NULL en una cabecera */
} ms_kv;

/* Devuelve false para detener la lectura; en ese caso debe rellenar err. */
typedef bool (*ms_kv_handler)(void *user, const ms_kv *kv, ms_error *err);

bool ms_kv_parse(const char *text, size_t len, ms_kv_handler handler, void *user, ms_error *err);

/* Entero en [min, max]. Si falla, el error nombra la clave, el valor y el rango. */
bool ms_kv_uint(const ms_kv *kv, uint64_t min, uint64_t max, uint64_t *out, ms_error *err);

/* Decimal en (min, max] si min_exclusive; si no, en [min, max]. */
bool ms_kv_decimal(const ms_kv *kv, double min, double max, bool min_exclusive, double *out,
                   ms_error *err);

#endif
