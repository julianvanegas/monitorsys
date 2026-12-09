/* Almacén de archivos en memoria de la plataforma fake. */
#include "platform/fake/fake_internal.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"
#include "core/base/str.h"

static fake_file *find_file(ms_fake *fake, const char *path) {
    for (size_t i = 0; i < fake->file_count; i++) {
        if (strcmp(fake->files[i].path, path) == 0) {
            return &fake->files[i];
        }
    }
    return NULL;
}

static fake_file *create_file(ms_fake *fake, const char *path) {
    void *files =
        ms_buf_grow(fake->files, &fake->file_cap, fake->file_count + 1, sizeof *fake->files);
    if (files == NULL) {
        return NULL;
    }
    fake->files = files;
    fake_file *file = &fake->files[fake->file_count++];
    memset(file, 0, sizeof *file);
    ms_strlcpy(file->path, path, sizeof file->path);
    return file;
}

static bool store(ms_fake *fake, const char *path, const char *data, size_t len,
                  ms_file_kind kind) {
    fake_file *file = find_file(fake, path);
    if (file == NULL && (file = create_file(fake, path)) == NULL) {
        return false;
    }
    char *copy = malloc(len + 1);
    if (copy == NULL) {
        return false;
    }
    memcpy(copy, data, len);
    copy[len] = '\0';
    free(file->data);
    file->data = copy;
    file->len = len;
    file->kind = kind;
    file->insecure = false; /* una escritura fija propietario y permisos correctos */
    return true;
}

bool ms_file_read(const char *path, size_t max_size, char **out, size_t *len,
                      ms_error *err) {
    fake_file *file = find_file(ms_fake_current(), path);
    if (file == NULL) {
        ms_error_set(err, 0, "no se puede abrir '%s': no existe", path);
        return false;
    }
    if (file->len > max_size) {
        ms_error_set(err, 0, "'%s' supera el tamaño máximo de %zu bytes", path, max_size);
        return false;
    }
    *out = malloc(file->len + 1);
    if (*out == NULL) {
        ms_error_set(err, 0, "memoria insuficiente");
        return false;
    }
    memcpy(*out, file->data, file->len + 1);
    *len = file->len;
    return true;
}

bool ms_file_write_atomic(const char *path, const char *data, size_t len,
                       ms_file_kind kind, ms_error *err) {
    ms_fake *fake = ms_fake_current();
    if (fake->fail_writes) {
        ms_error_set(err, 0, "no se puede escribir '%s': fallo simulado", path);
        return false;
    }
    if (!store(fake, path, data, len, kind)) {
        ms_error_set(err, 0, "memoria insuficiente");
        return false;
    }
    return true;
}

bool ms_file_check_secure(const char *path, ms_file_kind kind, ms_error *err) {
    fake_file *file = find_file(ms_fake_current(), path);
    if (file == NULL) {
        ms_error_set(err, 0, "'%s' no existe", path);
        return false;
    }
    if (file->insecure) {
        ms_error_set(err, 0, "'%s' no debe ser modificable por otros usuarios (permisos 0666)",
                     path);
        return false;
    }
    if (kind == MS_FILE_SECRET && file->kind != MS_FILE_SECRET) {
        ms_error_set(err, 0, "'%s' es legible por otros usuarios", path);
        return false;
    }
    return true;
}


void ms_fake_free_files(ms_fake *fake) {
    for (size_t i = 0; i < fake->file_count; i++) {
        free(fake->files[i].data);
    }
    free(fake->files);
}

bool ms_fake_put_file(ms_fake *fake, const char *path, const char *text, ms_file_kind kind) {
    return store(fake, path, text, strlen(text), kind);
}

const char *ms_fake_file_text(ms_fake *fake, const char *path, ms_file_kind *kind) {
    fake_file *file = find_file(fake, path);
    if (file == NULL) {
        return NULL;
    }
    if (kind != NULL) {
        *kind = file->kind;
    }
    return file->data;
}

void ms_fake_fail_writes(ms_fake *fake, bool fail) {
    fake->fail_writes = fail;
}

bool ms_fake_remove_file(ms_fake *fake, const char *path) {
    fake_file *file = find_file(fake, path);
    if (file == NULL) {
        return false;
    }
    free(file->data);
    fake_file *last = &fake->files[--fake->file_count];
    if (file != last) {
        *file = *last;
    }
    return true;
}

void ms_fake_set_file_insecure(ms_fake *fake, const char *path, bool insecure) {
    fake_file *file = find_file(fake, path);
    if (file != NULL) {
        file->insecure = insecure;
    }
}
