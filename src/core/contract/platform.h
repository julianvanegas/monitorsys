/*
 * Contrato de plataforma: lo único que el core y las aplicaciones saben del
 * sistema operativo. Son funciones normales; cada módulo de plataforma
 * (src/platform/linux, src/platform/fake) las implementa todas y CMake enlaza
 * exactamente uno en cada binario. Portar a otro sistema es escribir otro módulo.
 */
#ifndef MS_CORE_PLATFORM_H
#define MS_CORE_PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/base/compiler.h"
#include "core/base/error.h"
#include "core/contract/proc_list.h"
#include "core/contract/types.h"

/* ---- Ciclo de vida ----------------------------------------------------- */

/* Prepara la plataforma (en Linux: /proc y syslog). Llamar una vez al empezar. */
bool ms_platform_init(void);
/* Detiene el trabajo en segundo plano y libera los recursos. */
void ms_platform_shutdown(void);

/* ---- Procesos y sistema ------------------------------------------------ */

/* Añade a `out` (que quien llama vació) una muestra por proceso vivo. Los que
 * desaparecen durante la lectura se omiten. false solo si no se puede leer nada. */
bool ms_proc_read_all(ms_proc_list *out);
bool ms_sys_read_totals(ms_sys_totals *out);

/* ---- Reloj ------------------------------------------------------------- */

/* Nanosegundos de un reloj monótono que no se detiene en suspensión y que
 * comparte origen con ms_proc_key.start_ns (tiempo desde el arranque). */
uint64_t ms_clock_now_ns(void);
/* Segundos desde la época Unix; solo para fechar las alertas. */
int64_t ms_clock_wall_s(void);

/* ---- Registro del sistema (syslog en Linux) ---------------------------- */

typedef enum {
    MS_LOG_ERR,
    MS_LOG_WARNING,
    MS_LOG_INFO,
    MS_LOG_DEBUG,
} ms_log_level;

/* Debe poder llamarse desde cualquier hilo. */
void ms_log_write(ms_log_level level, const char *message);
/* Envoltorio estilo printf de ms_log_write (implementado en el core). */
void ms_logf(ms_log_level level, const char *fmt, ...) MS_PRINTF(2, 3);

/* ---- Entorno ----------------------------------------------------------- */

bool ms_env_hostname(char *buf, size_t size);
/* true si quien ejecuta tiene privilegios de administrador (root en Unix). */
bool ms_env_is_admin(void);
/* Directorio de monitorsys.conf y smtp.conf (/etc/monitorsys en Linux). */
const char *ms_env_config_dir(void);
/* Archivo donde el daemon guarda su PID (/run/monitorsys.pid en Linux). */
const char *ms_env_pid_file(void);

/* ---- Archivos de configuración ----------------------------------------- */

typedef enum {
    MS_FILE_PUBLIC, /* legible por todos, modificable solo por el administrador (0644 root) */
    MS_FILE_SECRET, /* legible y modificable solo por el administrador (0600 root) */
} ms_file_kind;

/* Lee el archivo completo en un búfer de malloc terminado en NUL (lo libera quien llama). */
bool ms_file_read(const char *path, size_t max_size, char **out, size_t *len, ms_error *err);
/* Reemplaza el archivo de forma atómica (temporal + renombrado) con el
 * propietario y los permisos que exige `kind`. */
bool ms_file_write_atomic(const char *path, const char *data, size_t len, ms_file_kind kind,
                          ms_error *err);
/* Falla, explicando el motivo, si propietario o permisos son más débiles de lo
 * que exige `kind` (p. ej., un secreto legible por otros usuarios). */
bool ms_file_check_secure(const char *path, ms_file_kind kind, ms_error *err);

/* ---- Servicio (daemon) ------------------------------------------------- */

typedef enum {
    MS_WAKE_TIMEOUT, /* venció el plazo */
    MS_WAKE_RELOAD,  /* se pidió recargar la configuración (SIGHUP) */
    MS_WAKE_STOP,    /* se pidió terminar de forma ordenada (SIGTERM, SIGINT) */
} ms_wake;

/* Prepara la recepción de recargas y paradas. Antes de crear hilos. */
bool ms_service_init_signals(ms_error *err);
/* Duerme hasta timeout_ns o hasta recibir una petición, lo que ocurra antes. */
ms_wake ms_service_wait(uint64_t timeout_ns);
/* Crea y bloquea el archivo de PID; falla si otro daemon ya lo tiene. */
bool ms_service_acquire_pid_file(const char *path, ms_error *err);
void ms_service_release_pid_file(const char *path);
/* Pide al daemon dueño del archivo de PID que recargue su configuración. */
bool ms_service_request_reload(const char *pid_path, ms_error *err);

/* ---- Trabajo en segundo plano ------------------------------------------ */

typedef void (*ms_job_fn)(void *job);

/*
 * Encola un trabajo sin bloquear. run(job) se ejecuta después en otro hilo y
 * debe liberar job; si se descarta sin ejecutarse (al detener la plataforma),
 * se llama discard(job). false si la cola está llena: job sigue siendo de quien llama.
 */
bool ms_executor_submit(ms_job_fn run, ms_job_fn discard, void *job);

/* ---- Terminal ---------------------------------------------------------- */

/* Muestra `prompt` y lee una línea sin el salto final; con echo = false no se
 * ve lo que se teclea. false al llegar al fin de la entrada. */
bool ms_terminal_read_line(const char *prompt, bool echo, char *buf, size_t size);

#endif
