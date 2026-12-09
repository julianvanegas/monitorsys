/*
 * Creación del transporte de correo de los binarios. Con MS_WITH_CURL usa
 * libcurl (biblioteca permitida para SMTP); sin ella, un transporte que siempre
 * falla explicando que el correo no está disponible en esta compilación.
 */
#ifndef MS_MAIL_TRANSPORT_FACTORY_H
#define MS_MAIL_TRANSPORT_FACTORY_H

#include <stdbool.h>

#include "core/base/error.h"
#include "core/channels/email/mail_transport.h"

/* Llamar una vez, antes de crear hilos. */
bool ms_mail_transport_open(ms_mail_transport *out, ms_error *err);
void ms_mail_transport_close(ms_mail_transport *transport);

#endif
