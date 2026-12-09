/*
 * Envío de un mensaje ya formateado (RFC 5322, líneas CRLF) a un servidor SMTP.
 * La implementación real usa libcurl; los tests usan un doble en memoria.
 */
#ifndef MS_CORE_MAIL_TRANSPORT_H
#define MS_CORE_MAIL_TRANSPORT_H

#include <stdbool.h>
#include <stddef.h>

#include "core/base/error.h"
#include "core/channels/email/smtp_config.h"

typedef struct {
    void *ctx;
    /* Debe poder llamarse desde cualquier hilo. Siempre con TLS: si el servidor
     * no lo ofrece, falla sin enviar. En caso de error, err lleva la respuesta
     * exacta del servidor cuando la hay. */
    bool (*send)(void *ctx, const ms_smtp_config *smtp, const char *message, size_t len,
                 ms_error *err);
    void (*destroy)(void *ctx); /* puede ser NULL */
} ms_mail_transport;

#endif
