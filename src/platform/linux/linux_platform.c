/*
 * Plataforma Linux: arranque y parada, lectura de procesos y totales, relojes,
 * identidad del host y registro en syslog. Las partes más grandes (archivos,
 * servicio, ejecutor, terminal, /proc) viven en sus propios archivos.
 */
#include <fcntl.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include "core/contract/platform.h"
#include "platform/linux/linux_parts.h"
#include "platform/linux/proc_parse.h"
#include "platform/linux/proc_reader.h"

#define SYSLOG_IDENT "monitorsys"
#define MEMINFO_BUF_SIZE 8192
#define LOADAVG_BUF_SIZE 128

static ms_proc_reader reader; /* /proc abierto durante toda la vida del proceso */

/* ---- Arranque y parada --------------------------------------------------------- */

bool ms_platform_init(void) {
    if (!ms_proc_reader_open(&reader)) {
        return false;
    }
    openlog(SYSLOG_IDENT, LOG_PID | LOG_NDELAY, LOG_DAEMON);
    ms_linux_executor_init();
    return true;
}

void ms_platform_shutdown(void) {
    ms_linux_executor_stop(); /* antes de cerrar syslog: el hilo del correo registra */
    ms_linux_service_close();
    ms_proc_reader_close(&reader);
    closelog();
}

/* ---- Procesos y totales del sistema ---------------------------------------------- */

bool ms_proc_read_all(ms_proc_list *out) {
    return ms_proc_reader_read(&reader, out);
}

bool ms_sys_read_totals(ms_sys_totals *out) {
    char meminfo[MEMINFO_BUF_SIZE];
    char loadavg[LOADAVG_BUF_SIZE];
    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    if (ms_linux_read_at(AT_FDCWD, "/proc/meminfo", meminfo, sizeof meminfo) <= 0 ||
        !ms_linux_parse_meminfo(meminfo, &out->mem_total_bytes, &out->mem_free_bytes)) {
        return false;
    }
    if (ms_linux_read_at(AT_FDCWD, "/proc/loadavg", loadavg, sizeof loadavg) <= 0 ||
        !ms_linux_parse_loadavg(loadavg, out->load_avg)) {
        return false;
    }
    out->cpu_count = cpus > 0 ? (uint32_t)cpus : 1;
    return true;
}

/* ---- Relojes ---------------------------------------------------------------------- */

/* CLOCK_BOOTTIME comparte origen con la hora de inicio de /proc/<pid>/stat
 * (tiempo desde el arranque) y sigue contando en suspensión. */
uint64_t ms_clock_now_ns(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME, &ts) != 0) {
        return 0;
    }
    return (uint64_t)ts.tv_sec * MS_NS_PER_SEC + (uint64_t)ts.tv_nsec;
}

int64_t ms_clock_wall_s(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0) {
        return 0;
    }
    return (int64_t)ts.tv_sec;
}

/* ---- Host, privilegios y rutas ----------------------------------------------------- */

bool ms_env_hostname(char *buf, size_t size) {
    if (size == 0 || gethostname(buf, size) != 0) {
        return false;
    }
    buf[size - 1] = '\0'; /* POSIX no garantiza el NUL final si se trunca */
    return true;
}

bool ms_env_is_admin(void) {
    return geteuid() == 0;
}

const char *ms_env_config_dir(void) {
    return MS_LINUX_CONFIG_DIR;
}

const char *ms_env_pid_file(void) {
    return MS_LINUX_PID_FILE;
}

/* ---- Registro: syslog(3), facility LOG_DAEMON ---------------------------------------- */

static int priority(ms_log_level level) {
    switch (level) {
    case MS_LOG_ERR:
        return LOG_ERR;
    case MS_LOG_WARNING:
        return LOG_WARNING;
    case MS_LOG_INFO:
        return LOG_INFO;
    case MS_LOG_DEBUG:
    default:
        return LOG_DEBUG;
    }
}

void ms_log_write(ms_log_level level, const char *message) {
    syslog(priority(level), "%s", message);
}
