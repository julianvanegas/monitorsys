/* Dibujo de la TUI: cabecera, tabla de procesos y barra inferior. */
#include "apps/monitorsys/render.h"

#include <stdio.h>
#include <string.h>

#include "apps/monitorsys/format.h"
#include "core/base/timefmt.h"

#define FIELD_MAX 32

/* Escribe una fila completa, rellenando con espacios hasta `cols`. */
static void put_line(const ms_screen *screen, int row, int cols, int attr, const char *text) {
    char line[MS_TUI_LINE_MAX];
    size_t width = cols > 0 ? (size_t)cols : 0;
    size_t used_cols;
    size_t bytes = ms_utf8_fit(text, width, &used_cols);
    if (bytes + (width - used_cols) >= sizeof line) { /* terminal enorme: se recorta */
        bytes = ms_utf8_fit(text, sizeof line / 2, &used_cols);
        width = used_cols;
    }
    memcpy(line, text, bytes);
    memset(line + bytes, ' ', width - used_cols);
    line[bytes + width - used_cols] = '\0';
    screen->put(screen->ctx, row, 0, attr, line);
}

static void describe_filters(const ms_tui_model *m, char *buf, size_t size) {
    int n = snprintf(buf, size, "%s", "");
    if (m->user_filter[0]) {
        n += snprintf(buf + n, size - (size_t)n, "usuario=%s ", m->user_filter);
    }
    if (m->text_filter[0] && (size_t)n < size) {
        n += snprintf(buf + n, size - (size_t)n, "texto=%s ", m->text_filter);
    }
    if (n == 0) {
        snprintf(buf, size, "ninguno");
    }
}

static void render_header(const ms_screen *screen, const ms_tui_state *st, int cols) {
    const ms_tui_model *m = &st->model;
    char line[MS_TUI_LINE_MAX];
    char when[MS_TIME_STR_MAX];
    char host[MS_HOST_MAX];
    char used[FIELD_MAX];
    char total[FIELD_MAX];
    char avail[FIELD_MAX];
    ms_format_utc(st->wall_time_s, when, sizeof when);
    ms_tui_sanitize(st->host, host, sizeof host);
    snprintf(line, sizeof line, "monitorsys en %s   %s   intervalo %u s", host, when,
             st->interval_sec);
    put_line(screen, 0, cols, MS_ATTR_TITLE, line);

    snprintf(line, sizeof line,
             "Procesos: %zu   mostrados: %zu   en exceso: %zu (%zu con alerta activa)   "
             "Carga: %.2f %.2f %.2f",
             m->row_count, m->view_count, m->exceeding_count, m->alerting_count, m->sys.load_avg[0],
             m->sys.load_avg[1], m->sys.load_avg[2]);
    put_line(screen, 1, cols, MS_ATTR_NORMAL, line);

    uint64_t used_bytes = m->sys.mem_total_bytes - m->sys.mem_free_bytes;
    ms_fmt_bytes(used_bytes, used, sizeof used);
    ms_fmt_bytes(m->sys.mem_total_bytes, total, sizeof total);
    ms_fmt_bytes(m->sys.mem_free_bytes, avail, sizeof avail);
    snprintf(line, sizeof line, "CPU: %u núcleos   Memoria: %s usados de %s (%s disponibles)",
             m->sys.cpu_count, used, total, avail);
    put_line(screen, 2, cols, MS_ATTR_NORMAL, line);

    char filters[3 * MS_LINE_EDIT_MAX];
    describe_filters(m, filters, sizeof filters);
    snprintf(line, sizeof line, "Orden: %s %s   Filtros: %s", ms_sort_key_name(m->sort),
             m->descending ? "(mayor primero)" : "(menor primero)", filters);
    put_line(screen, 3, cols, MS_ATTR_NORMAL, line);
}

static void render_footer(const ms_screen *screen, const ms_tui_state *st, int row, int cols) {
    char line[MS_TUI_LINE_MAX];
    if (st->edit.active) {
        snprintf(line, sizeof line, "%s%s_   (Intro acepta, Esc cancela)", st->edit.prompt,
                 st->edit.text);
    } else if (st->message[0] != '\0') {
        snprintf(line, sizeof line, "%s", st->message);
    } else {
        snprintf(line, sizeof line, "q salir  c/m/p/t ordenar  u usuario  / texto  r umbrales");
    }
    put_line(screen, row, cols, MS_ATTR_STATUS, line);
}

/* ---- Tabla de procesos: una fila por proceso, coloreada según sus excesos ---- */

static void format_row(const ms_tui_row *row, char *line, size_t size) {
    char cpu[FIELD_MAX];
    char mem[FIELD_MAX];
    char time[FIELD_MAX];
    char exceed[FIELD_MAX];
    if (row->cpu_valid) {
        snprintf(cpu, sizeof cpu, "%.1f", row->cpu_pct);
    } else {
        snprintf(cpu, sizeof cpu, "-");
    }
    ms_fmt_bytes(row->rss_bytes, mem, sizeof mem);
    ms_fmt_cputime(row->cpu_time_ns, time, sizeof time);
    ms_fmt_exceeding(row->exceeding, row->alerting, exceed, sizeof exceed);
    snprintf(line, size, "%7ld %-10.10s %6s %9s %11s %-15s %s", (long)row->pid, row->user, cpu,
             mem, time, exceed, row->command);
}

static int row_attr(const ms_tui_row *row, bool selected) {
    int attr = row->alerting   ? MS_ATTR_ALERTING
               : row->exceeding ? MS_ATTR_EXCEEDING
                                : MS_ATTR_NORMAL;
    return selected ? attr | MS_ATTR_REVERSE : attr;
}

static void render_table(const ms_screen *screen, ms_tui_state *state, int first_row, int rows,
                         int cols) {
    ms_tui_model *model = &state->model;
    put_line(screen, first_row - 1, cols, MS_ATTR_HEADER,
                    "    PID USUARIO      %CPU   MEMORIA  TIEMPO CPU EXCESO          COMANDO");
    state->page = rows > 0 ? (size_t)rows : 1;
    ms_tui_model_scroll(model, state->page);
    char line[MS_TUI_LINE_MAX];
    for (int i = 0; i < rows; i++) {
        size_t index = model->top + (size_t)i;
        if (index >= model->view_count) {
            break;
        }
        const ms_tui_row *row = model->view[index];
        format_row(row, line, sizeof line);
        put_line(screen, first_row + i, cols, row_attr(row, index == model->selected), line);
    }
    if (model->view_count == 0) {
        screen->put(screen->ctx, first_row, 2, MS_ATTR_NORMAL,
                    model->row_count == 0 ? "(sin procesos todavía)"
                                          : "(ningún proceso cumple los filtros)");
    }
}

void ms_tui_render(const ms_screen *screen, ms_tui_state *state) {
    int rows = 0;
    int cols = 0;
    screen->size(screen->ctx, &rows, &cols);
    screen->clear(screen->ctx);
    if (rows < MS_TUI_MIN_ROWS || cols < MS_TUI_MIN_COLS) {
        screen->put(screen->ctx, 0, 0, MS_ATTR_NORMAL, "Terminal demasiado pequeña para monitorsys");
    } else {
        render_header(screen, state, cols);
        render_table(screen, state, MS_TUI_HEADER_ROWS, rows - MS_TUI_HEADER_ROWS - 1, cols);
        render_footer(screen, state, rows - 1, cols);
    }
    screen->present(screen->ctx);
}
