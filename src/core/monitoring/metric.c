#include "core/monitoring/metric.h"

#include <stdio.h>

#include "core/contract/types.h"

const char *ms_metric_name(ms_metric metric) {
    switch (metric) {
    case MS_METRIC_CPU:
        return "cpu";
    case MS_METRIC_MEM:
        return "memoria";
    case MS_METRIC_CPUTIME:
        return "tiempo_cpu";
    default:
        return "desconocida";
    }
}

void ms_metric_format(ms_metric metric, double value, char *buf, size_t size) {
    switch (metric) {
    case MS_METRIC_CPU:
        snprintf(buf, size, "%.1f%%", value);
        break;
    case MS_METRIC_MEM:
        snprintf(buf, size, "%.1f MB", value / (double)MS_BYTES_PER_MB);
        break;
    case MS_METRIC_CPUTIME:
        snprintf(buf, size, "%.0f s", value / (double)MS_NS_PER_SEC);
        break;
    default:
        snprintf(buf, size, "%g", value);
        break;
    }
}
