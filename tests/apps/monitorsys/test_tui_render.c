/* Dibujo de la TUI sobre una pantalla en memoria: cabecera, colores y pie. */
#include "apps/monitorsys/keys.h"
#include "apps/monitorsys/render.h"
#include "core/base/str.h"
#include "fake_screen.h"
#include "test.h"

typedef struct {
    ms_proc_sample samples[3];
    ms_proc_stat stats[3];
    ms_eval_status status[3];
} data;

static void fill(data *d) {
    const char *cmds[] = {"cmd-normal", "cmd-excede", "cmd-alerta"};
    memset(d, 0, sizeof *d);
    for (int i = 0; i < 3; i++) {
        d->samples[i].key.pid = 100 + i;
        ms_strlcpy(d->samples[i].user, "ana", sizeof d->samples[i].user);
        ms_strlcpy(d->samples[i].cmdline, cmds[i], sizeof d->samples[i].cmdline);
        d->samples[i].rss_bytes = 500ULL * MS_BYTES_PER_MB;
        d->stats[i] = (ms_proc_stat){&d->samples[i], 10.0 * (i + 1), true, 0};
    }
    d->status[1] = (ms_eval_status){MS_METRIC_MASK(MS_METRIC_MEM), 0};
    d->status[2] = (ms_eval_status){MS_METRIC_MASK(MS_METRIC_CPU), MS_METRIC_MASK(MS_METRIC_CPU)};
}

static void setup(ms_tui_state *st, data *d) {
    memset(st, 0, sizeof *st);
    fill(d);
    ms_tui_model_init(&st->model);
    ms_sys_totals sys = {4, 8ULL << 30, 2ULL << 30, {0.5, 1.0, 1.5}};
    ms_tui_model_load(&st->model, d->stats, d->status, 3, &sys);
    ms_strlcpy(st->host, "srv1", sizeof st->host);
    st->interval_sec = 2;
}

static void test_header_table_and_colors(void) {
    ms_tui_state st;
    data d;
    setup(&st, &d);
    fake_screen fs;
    fake_screen_init(&fs, 24, 120, NULL);
    ms_screen screen = fake_screen_as(&fs);
    ms_tui_render(&screen, &st);
    CHECK(fake_screen_find(&fs, "monitorsys en srv1") == 0);
    CHECK(fake_screen_find(&fs, "Procesos: 3") == 1);
    CHECK(fake_screen_find(&fs, "en exceso: 2 (1 con alerta activa)") == 1);
    CHECK(fake_screen_find(&fs, "CPU: 4 núcleos") == 2);
    CHECK(fake_screen_find(&fs, "Orden: %CPU (mayor primero)") == 3);
    CHECK(fake_screen_find(&fs, "COMANDO") == 4);
    int alert = fake_screen_find(&fs, "cmd-alerta");
    int exceed = fake_screen_find(&fs, "cmd-excede");
    int normal = fake_screen_find(&fs, "cmd-normal");
    CHECK_EQ_INT(alert, 5); /* 30 % de CPU: primero */
    CHECK_EQ_INT(fs.attrs[alert], MS_ATTR_ALERTING | MS_ATTR_REVERSE); /* seleccionada */
    CHECK_EQ_INT(fs.attrs[exceed], MS_ATTR_EXCEEDING);
    CHECK_EQ_INT(fs.attrs[normal], MS_ATTR_NORMAL);
    CHECK(strstr(fs.cells[alert], "CPU!") != NULL);
    CHECK(strstr(fs.cells[exceed], " MEM ") != NULL);
    CHECK(strstr(fs.cells[normal], "500.0M") != NULL);
    CHECK_EQ_INT(st.page, 24 - MS_TUI_HEADER_ROWS - 1);
    CHECK(fake_screen_find(&fs, "q salir") == 23);
    ms_tui_model_free(&st.model);
}

static void test_prompt_and_small_terminal(void) {
    ms_tui_state st;
    data d;
    setup(&st, &d);
    fake_screen fs;
    fake_screen_init(&fs, 24, 100, NULL);
    ms_screen screen = fake_screen_as(&fs);
    ms_tui_handle_key(&st, 'u');
    ms_tui_handle_key(&st, 'b');
    ms_tui_render(&screen, &st);
    CHECK(fake_screen_find(&fs, "Usuario: b_") == 23);
    ms_tui_handle_key(&st, MS_KEY_ESC);
    ms_tui_render(&screen, &st);
    CHECK(fake_screen_find(&fs, "c/m/p/t ordenar") == 23); /* la barra lista las teclas */
    fake_screen_init(&fs, 5, 40, NULL);
    ms_tui_render(&screen, &st);
    CHECK(fake_screen_find(&fs, "demasiado pequeña") == 0);
    ms_tui_model_free(&st.model);
}

static void test_long_lines_are_clipped(void) {
    ms_tui_state st;
    data d;
    setup(&st, &d);
    memset(d.samples[0].cmdline, 'x', sizeof d.samples[0].cmdline - 1);
    d.samples[0].cmdline[sizeof d.samples[0].cmdline - 1] = '\0';
    ms_sys_totals sys = {1, 1, 1, {0, 0, 0}};
    ms_tui_model_load(&st.model, d.stats, d.status, 3, &sys);
    fake_screen fs;
    fake_screen_init(&fs, 24, 80, NULL);
    ms_screen screen = fake_screen_as(&fs);
    ms_tui_render(&screen, &st);
    for (int r = 0; r < 24; r++) {
        CHECK(strlen(fs.cells[r]) == 80);
    }
    ms_tui_model_free(&st.model);
}

int main(void) {
    RUN_TEST(test_header_table_and_colors);
    RUN_TEST(test_prompt_and_small_terminal);
    RUN_TEST(test_long_lines_are_clipped);
    return ms_test_report("tui_render");
}
