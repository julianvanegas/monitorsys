/* Estado privado de la plataforma fake, compartido por sus unidades de compilación. */
#ifndef MS_PLATFORM_FAKE_INTERNAL_H
#define MS_PLATFORM_FAKE_INTERNAL_H

#include "platform/fake/fake_platform.h"

#define MS_FAKE_LOG_MSG_MAX 2048
#define MS_FAKE_START_NS (1000ULL * MS_NS_PER_SEC)
#define MS_FAKE_WALL_BASE_S 1796774400LL /* 2026-12-09T00:00:00Z */

typedef struct {
    ms_proc_sample sample;
    double cpu_load_pct;
} fake_proc;

typedef struct {
    char path[256];
    char *data;
    size_t len;
    ms_file_kind kind;
    bool insecure;
} fake_file;

/* Evento programado: una petición al servicio o, si path no es NULL, un cambio
 * de archivo que se aplica en silencio al llegar su instante. */
typedef struct {
    uint64_t at_ns;
    ms_wake kind;
    char *path;
    char *text;
} fake_event;

typedef struct {
    ms_job_fn run;
    ms_job_fn discard;
    void *job;
} fake_job;

typedef struct {
    ms_log_level level;
    char message[MS_FAKE_LOG_MSG_MAX];
} fake_log;

struct ms_fake {
    fake_proc *procs;
    size_t proc_count;
    size_t proc_cap;
    fake_log *logs;
    size_t log_count;
    size_t log_cap;
    fake_file *files;
    size_t file_count;
    size_t file_cap;
    fake_event *events;
    size_t event_count;
    size_t event_cap;
    size_t wait_count;
    bool signals_ready;
    bool pid_locked;
    fake_job *jobs;
    size_t job_count;
    size_t job_cap;
    size_t job_capacity;
    char **inputs;
    size_t input_count;
    size_t input_cap;
    size_t input_next;
    size_t prompt_count;
    size_t hidden_prompt_count;
    ms_sys_totals system;
    uint64_t now_ns;
    bool admin;
    bool fail_reads;
    bool fail_writes;
};

#define MS_FAKE_DEFAULT_JOB_CAPACITY 8

/* El fake sobre el que actúan las funciones del contrato: el último creado. */
ms_fake *ms_fake_current(void);

void ms_fake_free_files(ms_fake *fake);
void ms_fake_free_events(ms_fake *fake);
void ms_fake_free_executor(ms_fake *fake);

#endif
