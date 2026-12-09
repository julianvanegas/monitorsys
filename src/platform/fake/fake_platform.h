/*
 * Plataforma "fake": implementación en memoria, totalmente controlable, del
 * contrato de plataforma. La usan los tests y sirve para compilar el core sin
 * código del sistema operativo. El tiempo solo avanza con ms_fake_advance.
 *
 * Las funciones del contrato actúan sobre el último fake creado con
 * ms_fake_create; los tests crean uno, lo usan y lo destruyen.
 */
#ifndef MS_PLATFORM_FAKE_H
#define MS_PLATFORM_FAKE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/contract/platform.h"

typedef struct ms_fake ms_fake;

ms_fake *ms_fake_create(void);
void ms_fake_destroy(ms_fake *fake);

/* Reloj: al avanzar, suma tiempo de CPU a cada proceso según su carga. */
void ms_fake_advance(ms_fake *fake, uint64_t ns);
uint64_t ms_fake_now(const ms_fake *fake);

/* Procesos. Uno nuevo empieza "ahora"; se fijan usuario, nombre, exe y cmdline. */
bool ms_fake_spawn(ms_fake *fake, int32_t pid, const char *user, const char *name);
bool ms_fake_kill(ms_fake *fake, int32_t pid);
/* Puntero válido hasta el siguiente spawn/kill. */
ms_proc_sample *ms_fake_find(ms_fake *fake, int32_t pid);
bool ms_fake_set_cpu_load(ms_fake *fake, int32_t pid, double cpu_pct);
bool ms_fake_set_rss(ms_fake *fake, int32_t pid, uint64_t bytes);
size_t ms_fake_process_count(const ms_fake *fake);

/* Entorno. */
void ms_fake_set_admin(ms_fake *fake, bool admin);
void ms_fake_fail_reads(ms_fake *fake, bool fail);

/* Archivos (en memoria). config_dir() es "./fake-etc". */
bool ms_fake_put_file(ms_fake *fake, const char *path, const char *text, ms_file_kind kind);
const char *ms_fake_file_text(ms_fake *fake, const char *path, ms_file_kind *kind);
void ms_fake_fail_writes(ms_fake *fake, bool fail);
bool ms_fake_remove_file(ms_fake *fake, const char *path);
/* Hace que ms_file_check_secure rechace el archivo (p. ej., modificable por otros). */
void ms_fake_set_file_insecure(ms_fake *fake, const char *path, bool insecure);

/* Servicio: programa una petición de recarga o parada delay_ns después de "ahora". */
void ms_fake_schedule(ms_fake *fake, uint64_t delay_ns, ms_wake kind);
/* Programa la sustitución del contenido de un archivo delay_ns después de "ahora". */
void ms_fake_schedule_file(ms_fake *fake, uint64_t delay_ns, const char *path, const char *text);
bool ms_fake_pid_locked(const ms_fake *fake);

/* Ejecutor: los trabajos encolados solo corren al llamar a ms_fake_run_jobs. */
size_t ms_fake_run_jobs(ms_fake *fake);
size_t ms_fake_pending_jobs(const ms_fake *fake);
void ms_fake_set_executor_capacity(ms_fake *fake, size_t capacity);

/* Terminal: líneas que devolverá ms_terminal_read_line, en orden; luego, fin de entrada. */
bool ms_fake_add_input(ms_fake *fake, const char *line);
/* Cuántas lecturas se pidieron sin eco (contraseñas). */
size_t ms_fake_hidden_prompts(const ms_fake *fake);

/* Líneas capturadas del registro del sistema. */
size_t ms_fake_log_count(const ms_fake *fake);
const char *ms_fake_log_message(const ms_fake *fake, size_t index, ms_log_level *level);

#endif
