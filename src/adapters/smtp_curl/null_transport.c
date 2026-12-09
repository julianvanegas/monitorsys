/* Transporte para compilaciones sin libcurl: nunca envía y lo explica. */
#include "adapters/smtp_curl/transport_factory.h"

static bool send_mail(void *ctx, const ms_smtp_config *smtp, const char *message, size_t len,
                      ms_error *err) {
    (void)ctx;
    (void)smtp;
    (void)message;
    (void)len;
    ms_error_set(err, 0, "esta compilación de monitorsys no incluye envío de correo "
                 "(compila con -DMS_WITH_CURL=ON)");
    return false;
}

bool ms_mail_transport_open(ms_mail_transport *out, ms_error *err) {
    (void)err;
    *out = (ms_mail_transport){.ctx = NULL, .send = send_mail, .destroy = NULL};
    return true;
}

void ms_mail_transport_close(ms_mail_transport *transport) {
    (void)transport;
}
