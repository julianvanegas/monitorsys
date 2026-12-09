#include "core/alerting/notifier.h"

void ms_notifier_init(ms_notifier *notifier) {
    notifier->count = 0;
}

bool ms_notifier_add(ms_notifier *notifier, ms_channel channel) {
    if (notifier->count >= MS_NOTIFIER_MAX_CHANNELS) {
        return false;
    }
    notifier->channels[notifier->count++] = channel;
    return true;
}

void ms_notifier_dispatch(ms_notifier *notifier, const ms_alert *alerts, size_t count) {
    if (count == 0) {
        return;
    }
    for (size_t i = 0; i < notifier->count; i++) {
        ms_channel *channel = &notifier->channels[i];
        ms_error err = {0};
        if (!channel->deliver(channel->ctx, alerts, count, &err)) {
            ms_logf(MS_LOG_ERR, "canal '%s' falló: %s", channel->name,
                    err.msg[0] ? err.msg : "error desconocido");
        }
    }
}

void ms_notifier_destroy(ms_notifier *notifier) {
    for (size_t i = 0; i < notifier->count; i++) {
        if (notifier->channels[i].destroy != NULL) {
            notifier->channels[i].destroy(notifier->channels[i].ctx);
        }
    }
    notifier->count = 0;
}
