#include "recording_channel.h"

static size_t delivery_counter; /* compartido: permite comprobar el orden entre canales */

static bool deliver(void *ctx, const ms_alert *alerts, size_t count, ms_error *err) {
    recording_channel *rec = ctx;
    rec->deliveries++;
    rec->last_order = ++delivery_counter;
    if (rec->fail) {
        ms_error_set(err, 0, "fallo simulado");
        return false;
    }
    for (size_t i = 0; i < count; i++) {
        ms_alert *copy = ms_alert_list_push(&rec->received);
        if (copy == NULL) {
            ms_error_set(err, 0, "memoria insuficiente");
            return false;
        }
        *copy = alerts[i];
    }
    return true;
}

void recording_channel_init(recording_channel *rec) {
    ms_alert_list_init(&rec->received);
    rec->deliveries = 0;
    rec->fail = false;
    rec->last_order = 0;
}

void recording_channel_free(recording_channel *rec) {
    ms_alert_list_free(&rec->received);
}

ms_channel recording_channel_as_channel(recording_channel *rec, const char *name) {
    ms_channel channel = {.name = name, .ctx = rec, .deliver = deliver, .destroy = NULL};
    return channel;
}
