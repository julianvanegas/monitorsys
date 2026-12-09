/*
 * Construcción de correos (RFC 5322, UTF-8, líneas CRLF). Los campos no
 * confiables se escapan y el asunto se limita a ASCII imprimible, así que un
 * nombre de proceso no puede inyectar cabeceras.
 */
#ifndef MS_CORE_MAIL_FORMAT_H
#define MS_CORE_MAIL_FORMAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/base/strbuf.h"
#include "core/channels/email/smtp_config.h"
#include "core/monitoring/alert.h"

/* Un correo con todas las alertas de un ciclo (count >= 1). */
bool ms_mail_alerts(const ms_smtp_config *smtp, int64_t now_s, const ms_alert *alerts,
                    size_t count, ms_strbuf *out);

/* Correo de prueba de monitorsysctl test-email. */
bool ms_mail_test(const ms_smtp_config *smtp, const char *host, int64_t now_s, ms_strbuf *out);

/* Copia `src` dejando solo ASCII imprimible (el resto pasa a '?'), truncando. */
void ms_ascii_safe(const char *src, char *dst, size_t size);

#endif
