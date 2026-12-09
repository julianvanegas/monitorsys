/*
 * Modelo de la tabla de procesos: copia los resultados de un ciclo del monitor
 * y mantiene la vista (filtrada y ordenada) y la fila seleccionada, que sigue al
 * mismo PID entre refrescos. No sabe nada de la pantalla.
 */
#ifndef MS_TUI_MODEL_H
#define MS_TUI_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/monitorsys/line_edit.h"
#include "core/contract/types.h"
#include "core/monitoring/cpu_sampler.h"
#include "core/monitoring/evaluator.h"

typedef enum { MS_SORT_CPU, MS_SORT_MEM, MS_SORT_PID, MS_SORT_CPUTIME } ms_sort_key;

typedef struct {
    int32_t pid;
    char user[MS_USER_MAX];
    char command[MS_CMDLINE_MAX]; /* saneado para la terminal */
    double cpu_pct;
    bool cpu_valid;
    uint64_t rss_bytes;
    uint64_t cpu_time_ns;
    uint8_t exceeding; /* MS_METRIC_MASK */
    uint8_t alerting;
} ms_tui_row;

typedef struct {
    ms_tui_row *rows;
    size_t row_count;
    size_t row_cap;
    const ms_tui_row **view; /* filas visibles, en orden */
    size_t view_count;
    size_t view_cap;
    ms_sort_key sort;
    bool descending;
    char user_filter[MS_LINE_EDIT_MAX];
    char text_filter[MS_LINE_EDIT_MAX];
    size_t selected; /* índice en la vista */
    size_t top;      /* primera fila visible */
    int32_t selected_pid;
    ms_sys_totals sys;
    size_t exceeding_count;
    size_t alerting_count;
} ms_tui_model;

void ms_tui_model_init(ms_tui_model *model);
void ms_tui_model_free(ms_tui_model *model);

/* Copia los procesos de un ciclo y recalcula la vista. false si falta memoria. */
bool ms_tui_model_load(ms_tui_model *model, const ms_proc_stat *stats,
                       const ms_eval_status *status, size_t count, const ms_sys_totals *sys);

/* Recalcula la vista tras cambiar orden o filtros; conserva el PID seleccionado. */
bool ms_tui_model_refresh(ms_tui_model *model);

/* Ordena por `key`; si ya era la clave, invierte el sentido. */
void ms_tui_model_sort_by(ms_tui_model *model, ms_sort_key key);

void ms_tui_model_set_user_filter(ms_tui_model *model, const char *user);
void ms_tui_model_set_text_filter(ms_tui_model *model, const char *text);

/* Mueve la selección `delta` filas (con tope en los extremos). */
void ms_tui_model_move(ms_tui_model *model, long delta);
/* Ajusta la primera fila visible para que la seleccionada se vea con `page` filas. */
void ms_tui_model_scroll(ms_tui_model *model, size_t page);

const char *ms_sort_key_name(ms_sort_key key);

#endif
