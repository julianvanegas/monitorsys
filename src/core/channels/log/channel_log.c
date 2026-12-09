#include "core/channels/log/channel_log.h"

#include "core/channels/log/alert_format.h"
#include "core/contract/platform.h"

static bool deliver(void *ctx, const ms_alert *alerts, size_t count, ms_error *err) {
    (void)ctx;
    (void)err;
    char line[MS_ALERT_LINE_MAX];
    for (size_t i = 0; i < count; i++) {
        ms_alert_format_line(&alerts[i], line, sizeof line);
        ms_log_write(MS_LOG_WARNING, line);
    }
    return true;
}

ms_channel ms_channel_log(void) {
    ms_channel channel = {.name = "syslog", .ctx = NULL, .deliver = deliver, .destroy = NULL};
    return channel;
}
