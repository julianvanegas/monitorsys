/*
 * Piezas internas de la plataforma Linux. Cada archivo implementa una parte
 * del contrato (core/contract/platform.h); estas son las funciones con las que
 * linux_platform.c arranca y detiene esas partes.
 */
#ifndef MS_LINUX_PARTS_H
#define MS_LINUX_PARTS_H

#include <stdbool.h>

#include "core/contract/platform.h"

#define MS_LINUX_CONFIG_DIR "/etc/monitorsys"
#define MS_LINUX_PID_FILE "/run/monitorsys.pid"

/* Ejecutor de segundo plano: un hilo y una cola acotada. stop descarta lo
 * pendiente y espera al trabajo en curso. */
#define MS_LINUX_EXECUTOR_CAPACITY 64
void ms_linux_executor_init(void);
void ms_linux_executor_stop(void);

/* Cierra el archivo de PID si el daemon no lo liberó. */
void ms_linux_service_close(void);

#endif
