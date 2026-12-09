/* Activación del canal de correo del daemon según monitorsys.conf y smtp.conf. */
#ifndef MS_DAEMON_EMAIL_SETUP_H
#define MS_DAEMON_EMAIL_SETUP_H

#include "core/channels/email/email_channel.h"
#include "core/config/config.h"

/*
 * Si `canales` incluye email, carga smtp.conf (exigiendo 0600 root) y activa el
 * canal; si smtp.conf falta, es inseguro o está incompleto, lo desactiva y lo
 * registra como ERR: la vigilancia y syslog siguen funcionando.
 */
void ms_daemon_setup_email(ms_email_channel *email, const ms_config *cfg, const char *smtp_path);

#endif
