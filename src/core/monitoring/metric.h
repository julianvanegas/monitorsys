/* Las tres métricas vigiladas y cómo se presentan sus valores. */
#ifndef MS_CORE_METRIC_H
#define MS_CORE_METRIC_H

#include <stddef.h>

typedef enum {
    MS_METRIC_CPU,     /* % de CPU sostenido, 100 = un núcleo completo */
    MS_METRIC_MEM,     /* memoria residente, bytes */
    MS_METRIC_CPUTIME, /* tiempo de CPU acumulado, nanosegundos */
    MS_METRIC_COUNT
} ms_metric;

const char *ms_metric_name(ms_metric metric);

/* Formatea para personas un valor en unidades del core (%, bytes, ns). */
void ms_metric_format(ms_metric metric, double value, char *buf, size_t size);

#endif
