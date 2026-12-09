#include "fake_transport.h"

#include <string.h>

#include "core/base/str.h"

static bool send_mail(void *ctx, const ms_smtp_config *smtp, const char *message, size_t len,
                      ms_error *err) {
    fake_transport *ft = ctx;
    ft->attempts++;
    ms_strbuf_free(&ft->last_message);
    ms_strbuf_append(&ft->last_message, message, len);
    ms_strlcpy(ft->last_server, smtp->server, sizeof ft->last_server);
    ms_strlcpy(ft->last_password, smtp->password, sizeof ft->last_password);
    if (ft->fail_with != NULL) {
        ms_error_set(err, 0, "%s", ft->fail_with);
        return false;
    }
    ft->sent++;
    return true;
}

void fake_transport_init(fake_transport *ft) {
    memset(ft, 0, sizeof *ft);
    ms_strbuf_init(&ft->last_message);
}

void fake_transport_free(fake_transport *ft) {
    ms_strbuf_free(&ft->last_message);
}

ms_mail_transport fake_transport_as(fake_transport *ft) {
    ms_mail_transport t = {.ctx = ft, .send = send_mail, .destroy = NULL};
    return t;
}
