/*
 * Ciclo de vida del daemon: carga la configuración, toma el archivo de PID,
 * vigila en cada intervalo, recarga ante SIGHUP sin reiniciarse y termina de
 * forma ordenada ante SIGTERM. Solo usa el contrato de plataforma.
 */
#ifndef MS_DAEMON_DAEMON_H
#define MS_DAEMON_DAEMON_H

#include "apps/monitorsysd/options.h"
#include "core/base/error.h"
#include "core/channels/email/mail_transport.h"
#include "core/contract/platform.h"

#define MS_DAEMON_EXIT_OK 0
#define MS_DAEMON_EXIT_FAILURE 1

/* Ejecuta el daemon hasta que se pida parar (la plataforma ya debe estar
 * iniciada). Las alertas por correo se envían con `transport` en segundo plano.
 * Si no puede arrancar, devuelve MS_DAEMON_EXIT_FAILURE y explica el motivo en
 * err (y en el registro). */
int ms_daemon_run(const ms_mail_transport *transport, const ms_daemon_options *opts,
                  ms_error *err);

#endif
