#include "core/channels/log/alert_format.h"

#include <stdio.h>

#include "core/base/escape.h"
#include "core/base/timefmt.h"
#include "core/monitoring/metric.h"

#define MS_VALUE_STR_MAX 32

void ms_alert_format_line(const ms_alert *alert, char *buf, size_t size) {
    char when[MS_TIME_STR_MAX];
    char value[MS_VALUE_STR_MAX];
    char limit[MS_VALUE_STR_MAX];
    char host[MS_HOST_MAX * 2];
    char user[MS_USER_MAX * 2];
    char command[MS_CMDLINE_MAX * 2];

    ms_format_utc(alert->wall_time_s, when, sizeof when);
    ms_metric_format(alert->metric, alert->value, value, sizeof value);
    ms_metric_format(alert->metric, alert->limit, limit, sizeof limit);
    ms_escape_text(alert->host, host, sizeof host);
    ms_escape_text(alert->user, user, sizeof user);
    ms_escape_text(alert->command, command, sizeof command);

    snprintf(buf, size,
             "ALERTA fecha=%s host=\"%s\" pid=%ld usuario=\"%s\" comando=\"%s\" metrica=%s "
             "valor=\"%s\" umbral=\"%s\" regla=global",
             when, host, (long)alert->pid, user, command, ms_metric_name(alert->metric), value,
             limit);
}
