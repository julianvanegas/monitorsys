/* Doble de prueba del transporte SMTP: guarda los mensajes o simula un fallo. */
#ifndef MS_TEST_FAKE_TRANSPORT_H
#define MS_TEST_FAKE_TRANSPORT_H

#include <stdbool.h>

#include "core/base/strbuf.h"
#include "core/channels/email/mail_transport.h"

typedef struct {
    size_t sent;            /* mensajes aceptados */
    size_t attempts;        /* llamadas a send() */
    ms_strbuf last_message; /* último mensaje recibido */
    char last_server[MS_SMTP_HOST_MAX];
    char last_password[MS_SMTP_PASSWORD_MAX];
    const char *fail_with;  /* si no es NULL, send() falla con este mensaje */
} fake_transport;

void fake_transport_init(fake_transport *ft);
void fake_transport_free(fake_transport *ft);
ms_mail_transport fake_transport_as(fake_transport *ft);

#endif
