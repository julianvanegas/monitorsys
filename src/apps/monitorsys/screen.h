/*
 * Interfaz de pantalla de la TUI. La lógica de la interfaz solo dibuja texto con
 * atributos lógicos y lee teclas; la implementación real usa ncurses y los tests
 * usan una pantalla en memoria.
 */
#ifndef MS_TUI_SCREEN_H
#define MS_TUI_SCREEN_H

/* Teclas: los caracteres se devuelven tal cual (0..255); las especiales, así. */
#define MS_KEY_NONE (-1) /* venció el plazo sin pulsación */
enum {
    MS_KEY_UP = 0x1000,
    MS_KEY_DOWN,
    MS_KEY_PGUP,
    MS_KEY_PGDN,
    MS_KEY_HOME,
    MS_KEY_END,
    MS_KEY_ENTER,
    MS_KEY_ESC,
    MS_KEY_BACKSPACE,
    MS_KEY_RESIZE,
};

/* Atributos lógicos; MS_ATTR_REVERSE se combina con cualquiera (fila seleccionada). */
typedef enum {
    MS_ATTR_NORMAL,
    MS_ATTR_TITLE,
    MS_ATTR_HEADER,    /* cabecera de la tabla */
    MS_ATTR_EXCEEDING, /* supera un umbral ahora mismo */
    MS_ATTR_ALERTING,  /* alerta activa (sostenida o en cooldown) */
    MS_ATTR_STATUS,    /* barra inferior */
    MS_ATTR_COUNT
} ms_attr;

#define MS_ATTR_REVERSE 0x100

typedef struct {
    void *ctx;
    void (*size)(void *ctx, int *rows, int *cols);
    void (*clear)(void *ctx);
    /* Escribe `text` (ya saneado) en (row, col), recortado al ancho de pantalla. */
    void (*put)(void *ctx, int row, int col, int attr, const char *text);
    void (*present)(void *ctx);
    /* Espera una tecla hasta timeout_ms; MS_KEY_NONE si no llega ninguna. */
    int (*read_key)(void *ctx, int timeout_ms);
} ms_screen;

#endif
