/*
 * Modelo de smtp.conf: servidor, puerto, tls, usuario, password y destino.
 * El remitente es siempre el usuario; la autenticación siempre usa usuario y
 * contraseña; sin TLS no se envía. Los mensajes de error nunca muestran la
 * contraseña.
 */
#ifndef MS_CORE_SMTP_CONFIG_H
#define MS_CORE_SMTP_CONFIG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/base/error.h"
#include "core/base/strbuf.h"
#include "core/contract/platform.h"

#define MS_SMTP_HOST_MAX 254
#define MS_SMTP_ADDR_MAX 255
#define MS_SMTP_PASSWORD_MAX 256
#define MS_SMTP_MAX_RECIPIENTS 16
#define MS_SMTP_FILE_MAX 16384

typedef enum { MS_TLS_SMTPS, MS_TLS_STARTTLS } ms_tls_mode;

typedef struct {
    char server[MS_SMTP_HOST_MAX];
    uint16_t port;
    ms_tls_mode tls;
    char user[MS_SMTP_ADDR_MAX]; /* también es el remitente */
    char password[MS_SMTP_PASSWORD_MAX];
    char recipients[MS_SMTP_MAX_RECIPIENTS][MS_SMTP_ADDR_MAX];
    size_t recipient_count;
} ms_smtp_config;

/* Valores iniciales: puerto 465 con smtps, el resto vacío. */
void ms_smtp_init(ms_smtp_config *smtp);
/* Borra la contraseña (y todo lo demás) de la memoria. */
void ms_smtp_wipe(ms_smtp_config *smtp);

/* Valida y asigna un campo por su nombre en el archivo (servidor, puerto...). */
bool ms_smtp_set_field(ms_smtp_config *smtp, const char *key, const char *value, ms_error *err);

/*
 * Aplica un par leído de smtp.conf. `seen` detecta claves repetidas; un valor
 * vacío deja el campo sin configurar. `line` se añade al mensaje de error.
 */
bool ms_smtp_apply(ms_smtp_config *smtp, uint32_t *seen, const char *key, const char *value,
                   int line, ms_error *err);

/* Falla nombrando el primer campo obligatorio que falta. */
bool ms_smtp_check_complete(const ms_smtp_config *smtp, ms_error *err);

/* Analiza el texto de smtp.conf. Con require_complete exige todos los campos. */
bool ms_smtp_parse(const char *text, size_t len, bool require_complete, ms_smtp_config *out,
                   ms_error *err);

/* Comprueba que el archivo sea secreto (0600 root), lo lee y lo valida completo. */
bool ms_smtp_load(const char *path, ms_smtp_config *out,
                  ms_error *err);

bool ms_smtp_serialize(const ms_smtp_config *smtp, ms_strbuf *out);

const char *ms_tls_mode_name(ms_tls_mode mode);

/* Destinatarios separados por ", " (para cabeceras y mensajes). */
void ms_smtp_recipients_text(const ms_smtp_config *smtp, char *buf, size_t size);

#endif
