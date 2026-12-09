/*
 * La TUI completa sobre la plataforma fake: refresco por intervalos, respuesta
 * inmediata a las teclas, filtros, resaltado según los umbrales y lectura de la
 * configuración sin privilegios.
 */
#include "apps/monitorsys/app.h"
#include "fake_screen.h"
#include "test.h"

#define CONF "./fake-etc/monitorsys.conf"

static ms_fake *world(const char *config) {
    ms_fake *fake = ms_fake_create(); /* sin privilegios de administrador */
    if (config != NULL) {
        ms_fake_put_file(fake, CONF, config, MS_FILE_PUBLIC);
    }
    ms_fake_spawn(fake, 10, "ana", "burn");
    ms_fake_set_cpu_load(fake, 10, 100);
    ms_fake_spawn(fake, 20, "bob", "big");
    ms_fake_set_rss(fake, 20, 500ULL * MS_BYTES_PER_MB);
    ms_fake_spawn(fake, 30, "bob", "idle");
    return fake;
}

static int run(fake_screen *fs) {
    ms_screen screen = fake_screen_as(fs);
    ms_tui_options opts = {NULL, 0};
    ms_error err = {0};
    return ms_tui_run(&screen, &opts, &err);
}

static void test_shows_processes_and_highlights_excess(void) {
    ms_fake *fake = world("[general]\nintervalo_seg = 2\n[global]\ncpu_pct_max = 80\n"
                          "mem_mb_max = 400\n");
    fake_screen fs;
    fake_screen_init(&fs, 24, 120, fake);
    fake_screen_press(&fs, 'x', 3000); /* deja pasar dos ciclos y pulsa una tecla */
    CHECK_EQ_INT(run(&fs), 0);
    int burn = fake_screen_find(&fs, "burn");
    int big = fake_screen_find(&fs, "big");
    CHECK(burn >= 5 && big >= 5);
    CHECK(strstr(fs.cells[burn], "100.0") != NULL); /* un núcleo completo */
    CHECK(strstr(fs.cells[big], "500.0M") != NULL);
    CHECK((fs.attrs[burn] & ~MS_ATTR_REVERSE) == MS_ATTR_ALERTING); /* sin sostenido: alerta */
    CHECK((fs.attrs[big] & ~MS_ATTR_REVERSE) == MS_ATTR_ALERTING);
    CHECK(strstr(fs.cells[burn], "CPU!") != NULL);
    CHECK(fake_screen_find(&fs, "Procesos: 3") == 1);
    ms_fake_destroy(fake);
}

static void test_sustained_cpu_shows_exceeding_before_alert(void) {
    ms_fake *fake = world("[global]\ncpu_pct_max = 80\ncpu_sostenido_seg = 30\n");
    fake_screen fs;
    fake_screen_init(&fs, 24, 120, fake);
    fake_screen_press(&fs, MS_KEY_RESIZE, 5000);
    CHECK_EQ_INT(run(&fs), 0);
    int burn = fake_screen_find(&fs, "burn");
    CHECK((fs.attrs[burn] & ~MS_ATTR_REVERSE) == MS_ATTR_EXCEEDING);
    CHECK(strstr(fs.cells[burn], "CPU ") != NULL && strstr(fs.cells[burn], "CPU!") == NULL);
    ms_fake_destroy(fake);
}

static void test_keys_respond_without_waiting_for_refresh(void) {
    ms_fake *fake = world("[general]\nintervalo_seg = 60\n");
    fake_screen fs;
    fake_screen_init(&fs, 24, 120, fake);
    fake_screen_press(&fs, 'u', 1000);
    fake_screen_press(&fs, 'b', 10);
    fake_screen_press(&fs, 'o', 10);
    fake_screen_press(&fs, 'b', 10);
    fake_screen_press(&fs, MS_KEY_ENTER, 10);
    fake_screen_press(&fs, 'm', 10);
    fake_screen_press(&fs, MS_KEY_RESIZE, 10);
    CHECK_EQ_INT(run(&fs), 0);
    CHECK(fake_screen_find(&fs, "Filtros: usuario=bob") == 3);
    CHECK(fake_screen_find(&fs, "Orden: memoria") == 3);
    CHECK_EQ_INT(fake_screen_find(&fs, "big"), 5); /* más memoria, primero */
    CHECK_EQ_INT(fake_screen_find(&fs, "burn"), -1);
    /* Todo ocurrió en ~1 s de reloj, muy por debajo del intervalo de 60 s. */
    CHECK(ms_fake_now(fake) < 1100ULL * MS_NS_PER_SEC / 1000 + 1000ULL * MS_NS_PER_SEC);
    ms_fake_destroy(fake);
}

static void test_missing_config_and_reload(void) {
    ms_fake *fake = world(NULL);
    fake_screen fs;
    fake_screen_init(&fs, 24, 120, fake);
    fake_screen_press(&fs, MS_KEY_RESIZE, 100);
    CHECK_EQ_INT(run(&fs), 0);
    CHECK(fake_screen_find(&fs, "Sin umbrales:") == 23);
    ms_fake_destroy(fake);

    fake = world(NULL);
    fake_screen_init(&fs, 24, 120, fake);
    ms_fake_put_file(fake, CONF, "[global]\nmem_mb_max = 100\n", MS_FILE_PUBLIC);
    fake_screen_press(&fs, 'r', 100);
    fake_screen_press(&fs, MS_KEY_RESIZE, 2500);
    CHECK_EQ_INT(run(&fs), 0);
    CHECK(fake_screen_find(&fs, "Umbrales leídos") == 23);
    CHECK(strstr(fs.cells[fake_screen_find(&fs, "big")], "MEM") != NULL);
    ms_fake_destroy(fake);
}

int main(void) {
    RUN_TEST(test_shows_processes_and_highlights_excess);
    RUN_TEST(test_sustained_cpu_shows_exceeding_before_alert);
    RUN_TEST(test_keys_respond_without_waiting_for_refresh);
    RUN_TEST(test_missing_config_and_reload);
    return ms_test_report("tui_app");
}
