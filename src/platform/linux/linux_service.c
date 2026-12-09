/*
 * Servicio en Linux. Las señales SIGHUP/SIGTERM/SIGINT se bloquean y se recogen
 * de forma síncrona con sigtimedwait, sin manejadores asíncronos. El archivo de
 * PID se mantiene abierto y bloqueado con flock mientras el daemon vive: así se
 * distingue un daemon vivo de un archivo obsoleto y se evita enviar SIGHUP a un
 * PID reutilizado por otro proceso.
 */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <time.h>
#include <unistd.h>

#include "core/base/str.h"
#include "platform/linux/linux_parts.h"

#define PID_BUF_SIZE 32

/* Estado único del servicio: señales esperadas y descriptor del archivo de PID. */
typedef struct {
    sigset_t signals;
    int pid_fd;
} service_state;

static service_state service = {.pid_fd = -1};

bool ms_service_init_signals(ms_error *err) {
    service_state *svc = &service;
    sigemptyset(&svc->signals);
    sigaddset(&svc->signals, SIGHUP);
    sigaddset(&svc->signals, SIGTERM);
    sigaddset(&svc->signals, SIGINT);
    if (sigprocmask(SIG_BLOCK, &svc->signals, NULL) != 0) {
        ms_error_set(err, 0, "no se pudieron bloquear las señales: %s", strerror(errno));
        return false;
    }
    signal(SIGPIPE, SIG_IGN); /* un socket SMTP cerrado no debe matar al daemon */
    return true;
}

static uint64_t monotonic_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * MS_NS_PER_SEC + (uint64_t)ts.tv_nsec;
}

ms_wake ms_service_wait(uint64_t timeout_ns) {
    service_state *svc = &service;
    uint64_t deadline = monotonic_now() + timeout_ns;
    for (;;) {
        uint64_t now = monotonic_now();
        uint64_t left = deadline > now ? deadline - now : 0;
        struct timespec ts = {(time_t)(left / MS_NS_PER_SEC), (long)(left % MS_NS_PER_SEC)};
        int sig = sigtimedwait(&svc->signals, NULL, &ts);
        if (sig == SIGHUP) {
            return MS_WAKE_RELOAD;
        }
        if (sig == SIGTERM || sig == SIGINT) {
            return MS_WAKE_STOP;
        }
        if (sig < 0 && errno == EINTR) {
            continue;
        }
        return MS_WAKE_TIMEOUT;
    }
}

static bool write_pid(int fd) {
    char buf[PID_BUF_SIZE];
    int n = snprintf(buf, sizeof buf, "%ld\n", (long)getpid());
    return n > 0 && ftruncate(fd, 0) == 0 && pwrite(fd, buf, (size_t)n, 0) == n;
}

bool ms_service_acquire_pid_file(const char *path, ms_error *err) {
    service_state *svc = &service;
    int fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0644);
    if (fd < 0) {
        ms_error_set(err, 0, "no se puede crear el archivo de PID '%s': %s", path,
                     strerror(errno));
        return false;
    }
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        close(fd);
        ms_error_set(err, 0, "ya hay otro monitorsysd en ejecución ('%s' está bloqueado)", path);
        return false;
    }
    if (!write_pid(fd)) {
        ms_error_set(err, 0, "no se puede escribir el archivo de PID '%s': %s", path,
                     strerror(errno));
        close(fd);
        return false;
    }
    svc->pid_fd = fd;
    return true;
}

void ms_service_release_pid_file(const char *path) {
    service_state *svc = &service;
    if (svc->pid_fd >= 0) {
        unlink(path); /* antes de soltar el bloqueo, para no borrar el de otro daemon */
        close(svc->pid_fd);
        svc->pid_fd = -1;
    }
}

static bool read_pid(int fd, pid_t *pid) {
    char buf[PID_BUF_SIZE];
    ssize_t n = pread(fd, buf, sizeof buf - 1, 0);
    if (n <= 0) {
        return false;
    }
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == ' ')) {
        n--;
    }
    uint64_t value;
    if (!ms_parse_u64_n(buf, (size_t)n, &value) || value <= 1 || value > INT32_MAX) {
        return false;
    }
    *pid = (pid_t)value;
    return true;
}

bool ms_service_request_reload(const char *pid_path, ms_error *err) {
    int fd = open(pid_path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        ms_error_set(err, 0, "el daemon no está en ejecución (no se puede abrir '%s': %s)",
                     pid_path, strerror(errno));
        return false;
    }
    bool running = flock(fd, LOCK_SH | LOCK_NB) != 0 && errno == EWOULDBLOCK;
    pid_t pid = 0;
    bool valid = running && read_pid(fd, &pid);
    close(fd);
    if (!running) {
        ms_error_set(err, 0, "el daemon no está en ejecución (archivo de PID obsoleto '%s')",
                     pid_path);
    } else if (!valid) {
        ms_error_set(err, 0, "el archivo de PID '%s' no contiene un PID válido", pid_path);
    } else if (kill(pid, SIGHUP) != 0) {
        ms_error_set(err, 0, "no se pudo enviar SIGHUP al daemon (PID %ld): %s", (long)pid,
                     strerror(errno));
    } else {
        return true;
    }
    return false;
}


void ms_linux_service_close(void) {
    if (service.pid_fd >= 0) { /* el daemon debió liberarlo; aquí solo se cierra */
        close(service.pid_fd);
        service.pid_fd = -1;
    }
}
