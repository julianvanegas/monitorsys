/*
 * Almacén de archivos de configuración: reemplazo atómico (archivo temporal en
 * el mismo directorio, fsync, renombrado y fsync del directorio) y comprobación
 * de propietario y permisos. Secretos: 0600 root:root; públicos: 0644 root:root.
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "platform/linux/linux_parts.h"

static mode_t mode_for(ms_file_kind kind) {
    return kind == MS_FILE_SECRET ? 0600 : 0644;
}

static bool write_all(int fd, const char *data, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, data, len);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return false;
        }
        data += n;
        len -= (size_t)n;
    }
    return true;
}

/* Hace duradero el renombrado; es opcional, los datos ya están en disco. */
static void sync_parent_dir(const char *path) {
    char dir[PATH_MAX];
    const char *slash = strrchr(path, '/');
    if (slash == NULL) {
        snprintf(dir, sizeof dir, ".");
    } else {
        snprintf(dir, sizeof dir, "%.*s", (int)(slash == path ? 1 : slash - path), path);
    }
    int fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
}

static bool fill_temp(int fd, const char *data, size_t len, ms_file_kind kind) {
    return fchmod(fd, mode_for(kind)) == 0 && (geteuid() != 0 || fchown(fd, 0, 0) == 0) &&
           write_all(fd, data, len) && fsync(fd) == 0;
}

bool ms_file_write_atomic(const char *path, const char *data, size_t len,
                         ms_file_kind kind, ms_error *err) {
    char tmp[PATH_MAX];
    if (snprintf(tmp, sizeof tmp, "%s.tmp.XXXXXX", path) >= (int)sizeof tmp) {
        ms_error_set(err, 0, "ruta demasiado larga: '%s'", path);
        return false;
    }
    int fd = mkostemp(tmp, O_CLOEXEC);
    if (fd < 0) {
        ms_error_set(err, 0, "no se puede crear un archivo temporal junto a '%s': %s", path,
                     strerror(errno));
        return false;
    }
    bool ok = fill_temp(fd, data, len, kind);
    int saved = errno;
    ok = close(fd) == 0 && ok;
    if (ok && rename(tmp, path) != 0) {
        saved = errno;
        ok = false;
    }
    if (!ok) {
        unlink(tmp);
        ms_error_set(err, 0, "no se puede escribir '%s': %s", path, strerror(saved));
        return false;
    }
    sync_parent_dir(path);
    return true;
}

bool ms_file_check_secure(const char *path, ms_file_kind kind, ms_error *err) {
    struct stat st;
    if (lstat(path, &st) != 0) {
        ms_error_set(err, 0, "no se puede comprobar '%s': %s", path, strerror(errno));
        return false;
    }
    mode_t perms = st.st_mode & 07777;
    if (!S_ISREG(st.st_mode)) {
        ms_error_set(err, 0, "'%s' no es un archivo normal (¿enlace simbólico?)", path);
    } else if (st.st_uid != 0) {
        ms_error_set(err, 0, "'%s' debe pertenecer a root (propietario actual: uid %u)", path,
                     (unsigned)st.st_uid);
    } else if (perms & 022) {
        ms_error_set(err, 0, "'%s' no debe ser modificable por otros usuarios (permisos %04o)",
                     path, (unsigned)perms);
    } else if (kind == MS_FILE_SECRET && (perms & 077)) {
        ms_error_set(err, 0, "'%s' no debe ser legible por otros usuarios (permisos %04o, "
                     "se requiere 0600)", path, (unsigned)perms);
    } else {
        return true;
    }
    return false;
}

static bool read_fd(int fd, const char *path, size_t max_size, char **out, size_t *len,
                    ms_error *err) {
    char *buf = malloc(max_size + 2);
    if (buf == NULL) {
        ms_error_set(err, 0, "memoria insuficiente para leer '%s'", path);
        return false;
    }
    size_t total = 0;
    for (;;) {
        ssize_t n = read(fd, buf + total, max_size + 1 - total); /* +1 detecta si sobra tamaño */
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            ms_error_set(err, 0, "error al leer '%s': %s", path, strerror(errno));
            break;
        }
        if (n == 0) {
            buf[total] = '\0';
            *out = buf;
            *len = total;
            return true;
        }
        total += (size_t)n;
        if (total > max_size) {
            ms_error_set(err, 0, "'%s' supera el tamaño máximo de %zu bytes", path, max_size);
            break;
        }
    }
    free(buf);
    return false;
}

bool ms_file_read(const char *path, size_t max_size, char **out, size_t *len,
                      ms_error *err) {
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) {
        ms_error_set(err, 0, "no se puede abrir '%s': %s", path, strerror(errno));
        return false;
    }
    struct stat st;
    bool ok = false;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        ms_error_set(err, 0, "'%s' no es un archivo normal", path);
    } else {
        ok = read_fd(fd, path, max_size, out, len, err);
    }
    close(fd);
    return ok;
}

