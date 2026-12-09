/*
 * Órdenes de monitorsysctl. Solo usa el contrato de plataforma y escribe en los
 * FILE* recibidos, así que se prueba entera con la plataforma fake.
 */
#ifndef MS_CTL_CTL_H
#define MS_CTL_CTL_H

#include <stdio.h>

#include "apps/monitorsysctl/ctl_args.h"
#include "core/channels/email/mail_transport.h"
#include "core/config/config_paths.h"

#define MS_CTL_EXIT_OK 0
#define MS_CTL_EXIT_ERROR 1
#define MS_CTL_EXIT_USAGE 2

typedef struct {
    const ms_mail_transport *transport;
    FILE *out;
    FILE *err;
    ms_config_paths paths;
    const char *pid_path;
} ms_ctl;

/* Ejecuta la orden ya analizada (la plataforma ya debe estar iniciada). La
 * rechaza si quien la ejecuta no es administrador. */
int ms_ctl_run(const ms_mail_transport *transport, const ms_ctl_args *args, FILE *out,
               FILE *err);

/* Órdenes individuales (ctl_config.c y ctl_smtp.c). */
int ms_ctl_show(ms_ctl *ctl);
int ms_ctl_edit(ms_ctl *ctl, const ms_ctl_args *args);
int ms_ctl_smtp_set(ms_ctl *ctl);
int ms_ctl_test_email(ms_ctl *ctl);

/* Pide al daemon que recargue; si no está en marcha, solo avisa. */
void ms_ctl_notify_daemon(ms_ctl *ctl);

#endif
