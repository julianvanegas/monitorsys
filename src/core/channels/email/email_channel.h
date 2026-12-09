/*
 * Canal de correo. deliver() solo construye el mensaje y lo encola en el
 * ejecutor de la plataforma, así que nunca bloquea el ciclo de vigilancia. El
 * envío ocurre en segundo plano; si falla, se registra como ERR en el registro
 * del sistema y el daemon sigue. Cada trabajo lleva su propia copia de la
 * configuración SMTP: una recarga no afecta a los correos ya encolados.
 */
#ifndef MS_CORE_EMAIL_CHANNEL_H
#define MS_CORE_EMAIL_CHANNEL_H

#include <stdbool.h>

#include "core/alerting/channel.h"
#include "core/channels/email/mail_transport.h"
#include "core/channels/email/smtp_config.h"

typedef struct ms_email_channel ms_email_channel;

/* Los envíos se encolan con ms_executor_submit y sus resultados se registran con
 * ms_logf. El contexto del transporte debe vivir hasta que termine el último
 * envío encolado (cada trabajo copia la estructura del transporte). */
ms_email_channel *ms_email_channel_create(const ms_mail_transport *transport);
void ms_email_channel_destroy(ms_email_channel *channel);

/* Activa el canal con esta configuración (se copia) o lo desactiva con NULL. */
void ms_email_channel_configure(ms_email_channel *channel, const ms_smtp_config *smtp);
bool ms_email_channel_enabled(const ms_email_channel *channel);

/* Vista de canal para el notificador; no lo destruye (lo hace quien lo creó). */
ms_channel ms_email_channel_as_channel(ms_email_channel *channel);

#endif
