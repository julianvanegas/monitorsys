/*
 * Servicio de la plataforma fake. Las esperas avanzan el reloj virtual en lugar
 * de dormir, y los tests programan peticiones de recarga o parada en instantes
 * concretos con ms_fake_schedule.
 */
#include "platform/fake/fake_internal.h"

#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"

/* Tope de seguridad: un test que olvida programar la parada no se cuelga. */
#define FAKE_MAX_WAITS 1000000

bool ms_service_init_signals(ms_error *err) {
    (void)err;
    ms_fake_current()->signals_ready = true;
    return true;
}

static size_t earliest_event(const ms_fake *fake, uint64_t deadline, bool *found) {
    size_t best = 0;
    *found = false;
    for (size_t i = 0; i < fake->event_count; i++) {
        if (fake->events[i].at_ns <= deadline &&
            (!*found || fake->events[i].at_ns < fake->events[best].at_ns)) {
            best = i;
            *found = true;
        }
    }
    return best;
}

static fake_event take_event(ms_fake *fake, size_t i) {
    fake_event event = fake->events[i];
    size_t last = --fake->event_count;
    if (i != last) {
        fake->events[i] = fake->events[last];
    }
    if (event.at_ns > fake->now_ns) {
        ms_fake_advance(fake, event.at_ns - fake->now_ns);
    }
    return event;
}

ms_wake ms_service_wait(uint64_t timeout_ns) {
    ms_fake *fake = ms_fake_current();
    if (++fake->wait_count > FAKE_MAX_WAITS) {
        return MS_WAKE_STOP;
    }
    uint64_t deadline = fake->now_ns + timeout_ns;
    for (;;) {
        bool found;
        size_t i = earliest_event(fake, deadline, &found);
        if (!found) {
            ms_fake_advance(fake, deadline - fake->now_ns);
            return MS_WAKE_TIMEOUT;
        }
        fake_event event = take_event(fake, i);
        if (event.path == NULL) {
            return event.kind;
        }
        ms_fake_put_file(fake, event.path, event.text, MS_FILE_PUBLIC);
        free(event.path);
        free(event.text);
    }
}

bool ms_service_acquire_pid_file(const char *path, ms_error *err) {
    ms_fake *fake = ms_fake_current();
    if (fake->pid_locked) {
        ms_error_set(err, 0, "ya hay otro monitorsysd en ejecución ('%s' está bloqueado)", path);
        return false;
    }
    fake->pid_locked = true;
    return ms_fake_put_file(fake, path, "4242\n", MS_FILE_PUBLIC);
}

void ms_service_release_pid_file(const char *path) {
    ms_fake *fake = ms_fake_current();
    fake->pid_locked = false;
    ms_fake_remove_file(fake, path);
}

bool ms_service_request_reload(const char *pid_path, ms_error *err) {
    ms_fake *fake = ms_fake_current();
    if (!fake->pid_locked) {
        ms_error_set(err, 0, "el daemon no está en ejecución (no se puede abrir '%s')", pid_path);
        return false;
    }
    ms_fake_schedule(fake, 0, MS_WAKE_RELOAD);
    return true;
}


static void push_event(ms_fake *fake, fake_event event) {
    void *events =
        ms_buf_grow(fake->events, &fake->event_cap, fake->event_count + 1, sizeof *fake->events);
    if (events == NULL) {
        free(event.path);
        free(event.text);
        return;
    }
    fake->events = events;
    fake->events[fake->event_count++] = event;
}

static char *copy_text(const char *text) {
    size_t len = strlen(text) + 1;
    char *copy = malloc(len);
    if (copy != NULL) {
        memcpy(copy, text, len);
    }
    return copy;
}

void ms_fake_schedule(ms_fake *fake, uint64_t delay_ns, ms_wake kind) {
    push_event(fake, (fake_event){fake->now_ns + delay_ns, kind, NULL, NULL});
}

void ms_fake_schedule_file(ms_fake *fake, uint64_t delay_ns, const char *path, const char *text) {
    fake_event event = {fake->now_ns + delay_ns, MS_WAKE_TIMEOUT, copy_text(path), copy_text(text)};
    if (event.path == NULL || event.text == NULL) {
        free(event.path);
        free(event.text);
        return;
    }
    push_event(fake, event);
}

void ms_fake_free_events(ms_fake *fake) {
    for (size_t i = 0; i < fake->event_count; i++) {
        free(fake->events[i].path);
        free(fake->events[i].text);
    }
    free(fake->events);
}

bool ms_fake_pid_locked(const ms_fake *fake) {
    return fake->pid_locked;
}
