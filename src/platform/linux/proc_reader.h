/*
 * Recorre /proc. Cada proceso se lee mediante un descriptor de su propio
 * directorio /proc/<pid>; así, si el PID se recicla a mitad de la lectura, las
 * lecturas fallan (ESRCH) en lugar de mezclar dos procesos sin avisar.
 */
#ifndef MS_LINUX_PROC_READER_H
#define MS_LINUX_PROC_READER_H

#include <dirent.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#include "core/contract/proc_list.h"
#include "core/contract/types.h"

/*
 * Caché uid -> nombre de usuario. La búsqueda pasa por NSS (getpwuid_r), que
 * puede ser lenta (LDAP...), así que los resultados se guardan. Cuando se
 * llena, se vacía y vuelve a empezar.
 */
#define MS_USER_CACHE_MAX 256

typedef struct {
    uint32_t uid;
    char name[MS_USER_MAX];
} ms_user_entry;

typedef struct {
    ms_user_entry entries[MS_USER_CACHE_MAX];
    size_t count;
} ms_user_cache;

typedef struct {
    DIR *proc_dir;
    uint64_t clock_hz;
    uint64_t page_size;
    ms_user_cache users;
} ms_proc_reader;

bool ms_proc_reader_open(ms_proc_reader *reader);
void ms_proc_reader_close(ms_proc_reader *reader);

/* Añade una muestra por cada proceso legible. */
bool ms_proc_reader_read(ms_proc_reader *reader, ms_proc_list *out);

/*
 * Lee hasta size - 1 bytes de `path` (relativo a dir_fd, o absoluto) y termina
 * el búfer en NUL. Reintenta ante EINTR. Devuelve los bytes leídos, o -1 con
 * errno (ENOENT/ESRCH si el proceso desapareció entretanto).
 */
ssize_t ms_linux_read_at(int dir_fd, const char *path, char *buf, size_t size);

#endif
