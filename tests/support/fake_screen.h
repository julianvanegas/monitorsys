/*
 * Pantalla en memoria para probar la TUI: guarda el texto y el atributo de cada
 * fila y devuelve teclas programadas. Las esperas avanzan el reloj de la
 * plataforma fake, así que el tiempo de la TUI es virtual y reproducible.
 */
#ifndef MS_TEST_FAKE_SCREEN_H
#define MS_TEST_FAKE_SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#include "apps/monitorsys/screen.h"
#include "platform/fake/fake_platform.h"

#define FAKE_SCREEN_ROWS 60
#define FAKE_SCREEN_COLS 240
#define FAKE_SCREEN_KEYS 64

typedef struct {
    int key;
    int wait_ms; /* tiempo que tarda en llegar desde la tecla anterior */
} fake_key;

typedef struct {
    int rows;
    int cols;
    char cells[FAKE_SCREEN_ROWS][FAKE_SCREEN_COLS + 1];
    int attrs[FAKE_SCREEN_ROWS]; /* atributo de lo último escrito en cada fila */
    fake_key keys[FAKE_SCREEN_KEYS];
    size_t key_count;
    size_t key_next;
    ms_fake *fake;
    size_t frames;
    size_t reads;
} fake_screen;

void fake_screen_init(fake_screen *fs, int rows, int cols, ms_fake *fake);
ms_screen fake_screen_as(fake_screen *fs);

/* Programa una tecla que llega wait_ms después de la anterior. Sin teclas
 * pendientes, la pantalla devuelve 'q' para que la TUI termine. */
void fake_screen_press(fake_screen *fs, int key, int wait_ms);

/* Fila en la que aparece `needle` por primera vez, o -1. */
int fake_screen_find(const fake_screen *fs, const char *needle);

#endif
