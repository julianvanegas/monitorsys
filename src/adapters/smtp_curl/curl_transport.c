/*
 * Transporte SMTP con libcurl. Siempre exige TLS (CURLUSESSL_ALL): con smtps
 * desde la conexión; con starttls, si el servidor no ofrece STARTTLS no se
 * envía nada. Se guarda la última respuesta del servidor para mostrar el error
 * SMTP exacto; nunca se guarda lo que envía el cliente (contiene la contraseña).
 */
#include <curl/curl.h>
#include <stdio.h>
#include <string.h>

#include "adapters/smtp_curl/transport_factory.h"
#include "core/base/str.h"

#define CONNECT_TIMEOUT_S 10L
#define TOTAL_TIMEOUT_S 30L
#define URL_MAX 300
#define ADDR_MAX (MS_SMTP_ADDR_MAX + 2)
#define REPLY_MAX 256

typedef struct {
    const char *data;
    size_t len;
    size_t pos;
} upload;

static size_t read_upload(char *buf, size_t size, size_t nitems, void *userp) {
    upload *up = userp;
    size_t room = size * nitems;
    size_t left = up->len - up->pos;
    size_t n = left < room ? left : room;
    memcpy(buf, up->data + up->pos, n);
    up->pos += n;
    return n;
}

/* Conserva la última línea recibida del servidor (p. ej. "535 5.7.8 ..."). */
static int capture_reply(CURL *handle, curl_infotype type, char *data, size_t size, void *userp) {
    (void)handle;
    if (type == CURLINFO_HEADER_IN && size > 0) {
        char *reply = userp;
        while (size > 0 && (data[size - 1] == '\n' || data[size - 1] == '\r')) {
            size--;
        }
        ms_strlcpy_n(reply, REPLY_MAX, data, size);
    }
    return 0;
}

static struct curl_slist *recipient_list(const ms_smtp_config *smtp) {
    struct curl_slist *list = NULL;
    for (size_t i = 0; i < smtp->recipient_count; i++) {
        char addr[ADDR_MAX + 2];
        snprintf(addr, sizeof addr, "<%s>", smtp->recipients[i]);
        struct curl_slist *next = curl_slist_append(list, addr);
        if (next == NULL) {
            curl_slist_free_all(list);
            return NULL;
        }
        list = next;
    }
    return list;
}

static void configure(CURL *curl, const ms_smtp_config *smtp, const char *url, const char *from,
                      struct curl_slist *rcpt, upload *up, char *errbuf, char *reply) {
    curl_easy_setopt(curl, CURLOPT_URL, url);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "smtp,smtps");
#endif
    curl_easy_setopt(curl, CURLOPT_USE_SSL, (long)CURLUSESSL_ALL);
    curl_easy_setopt(curl, CURLOPT_USERNAME, smtp->user);
    curl_easy_setopt(curl, CURLOPT_PASSWORD, smtp->password);
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, from);
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, rcpt);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, read_upload);
    curl_easy_setopt(curl, CURLOPT_READDATA, up);
    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, CONNECT_TIMEOUT_S);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, TOTAL_TIMEOUT_S);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L); /* obligatorio fuera del hilo principal */
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errbuf);
    curl_easy_setopt(curl, CURLOPT_DEBUGFUNCTION, capture_reply);
    curl_easy_setopt(curl, CURLOPT_DEBUGDATA, reply);
    curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L); /* necesario para recibir las respuestas */
}

static bool send_mail(void *ctx, const ms_smtp_config *smtp, const char *message, size_t len,
                      ms_error *err) {
    (void)ctx;
    char url[URL_MAX];
    char from[ADDR_MAX + 2];
    char errbuf[CURL_ERROR_SIZE] = "";
    char reply[REPLY_MAX] = "";
    upload up = {message, len, 0};
    snprintf(url, sizeof url, "%s://%s:%u", smtp->tls == MS_TLS_SMTPS ? "smtps" : "smtp",
             smtp->server, (unsigned)smtp->port);
    snprintf(from, sizeof from, "<%s>", smtp->user);
    CURL *curl = curl_easy_init();
    struct curl_slist *rcpt = recipient_list(smtp);
    if (curl == NULL || rcpt == NULL) {
        curl_slist_free_all(rcpt);
        curl_easy_cleanup(curl);
        ms_error_set(err, 0, "no se pudo preparar el envío (memoria insuficiente)");
        return false;
    }
    configure(curl, smtp, url, from, rcpt, &up, errbuf, reply);
    CURLcode rc = curl_easy_perform(curl);
    curl_slist_free_all(rcpt);
    curl_easy_cleanup(curl);
    if (rc == CURLE_OK) {
        return true;
    }
    ms_error_set(err, 0, "%s (%s:%u)%s%s", errbuf[0] ? errbuf : curl_easy_strerror(rc),
                 smtp->server, (unsigned)smtp->port, reply[0] ? "; respuesta del servidor: " : "",
                 reply);
    return false;
}

static void destroy(void *ctx) {
    (void)ctx;
    curl_global_cleanup();
}

bool ms_mail_transport_open(ms_mail_transport *out, ms_error *err) {
    if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
        ms_error_set(err, 0, "no se pudo inicializar libcurl");
        return false;
    }
    *out = (ms_mail_transport){.ctx = NULL, .send = send_mail, .destroy = destroy};
    return true;
}

void ms_mail_transport_close(ms_mail_transport *transport) {
    if (transport->destroy != NULL) {
        transport->destroy(transport->ctx);
    }
}
