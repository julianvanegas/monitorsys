#include "adapters/curses/curses_screen.h"

#include <curses.h>
#include <locale.h>

#define ESC_DELAY_MS 25

enum { PAIR_EXCEEDING = 1, PAIR_ALERTING, PAIR_TITLE };

static chtype attributes[MS_ATTR_COUNT];

static void setup_attributes(void) {
    attributes[MS_ATTR_NORMAL] = A_NORMAL;
    attributes[MS_ATTR_TITLE] = A_BOLD;
    attributes[MS_ATTR_HEADER] = A_REVERSE | A_BOLD;
    attributes[MS_ATTR_EXCEEDING] = A_BOLD;
    attributes[MS_ATTR_ALERTING] = A_BOLD | A_UNDERLINE;
    attributes[MS_ATTR_STATUS] = A_REVERSE;
    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(PAIR_EXCEEDING, COLOR_YELLOW, -1);
        init_pair(PAIR_ALERTING, COLOR_RED, -1);
        init_pair(PAIR_TITLE, COLOR_CYAN, -1);
        attributes[MS_ATTR_EXCEEDING] = COLOR_PAIR(PAIR_EXCEEDING) | A_BOLD;
        attributes[MS_ATTR_ALERTING] = COLOR_PAIR(PAIR_ALERTING) | A_BOLD;
        attributes[MS_ATTR_TITLE] = COLOR_PAIR(PAIR_TITLE) | A_BOLD;
    }
}

static void size(void *ctx, int *rows, int *cols) {
    (void)ctx;
    getmaxyx(stdscr, *rows, *cols);
}

static void clear_screen(void *ctx) {
    (void)ctx;
    erase();
}

static void put(void *ctx, int row, int col, int attr, const char *text) {
    (void)ctx;
    int base = attr & ~MS_ATTR_REVERSE;
    chtype a = (base >= 0 && base < MS_ATTR_COUNT) ? attributes[base] : A_NORMAL;
    if (attr & MS_ATTR_REVERSE) {
        a |= A_REVERSE;
    }
    attron(a);
    mvaddnstr(row, col, text, -1);
    attroff(a);
}

static void present(void *ctx) {
    (void)ctx;
    refresh();
}

static int translate(int ch) {
    switch (ch) {
    case ERR:
        return MS_KEY_NONE;
    case KEY_UP:
        return MS_KEY_UP;
    case KEY_DOWN:
        return MS_KEY_DOWN;
    case KEY_PPAGE:
        return MS_KEY_PGUP;
    case KEY_NPAGE:
        return MS_KEY_PGDN;
    case KEY_HOME:
        return MS_KEY_HOME;
    case KEY_END:
        return MS_KEY_END;
    case KEY_ENTER:
    case '\n':
    case '\r':
        return MS_KEY_ENTER;
    case 27:
        return MS_KEY_ESC;
    case KEY_BACKSPACE:
    case 127:
    case 8:
        return MS_KEY_BACKSPACE;
    case KEY_RESIZE:
        return MS_KEY_RESIZE;
    default:
        return (ch >= 0 && ch <= 0xff) ? ch : MS_KEY_NONE;
    }
}

static int read_key(void *ctx, int timeout_ms) {
    (void)ctx;
    timeout(timeout_ms);
    return translate(getch());
}

bool ms_curses_screen_open(ms_screen *screen) {
    setlocale(LC_CTYPE, ""); /* solo el juego de caracteres: los números siguen con '.' */
    if (initscr() == NULL) {
        return false;
    }
    raw();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    set_escdelay(ESC_DELAY_MS);
    setup_attributes();
    *screen = (ms_screen){.ctx = NULL,
                          .size = size,
                          .clear = clear_screen,
                          .put = put,
                          .present = present,
                          .read_key = read_key};
    return true;
}

void ms_curses_screen_close(ms_screen *screen) {
    (void)screen;
    endwin();
}
