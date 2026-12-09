#include "fake_screen.h"

#include <string.h>

#define NS_PER_MS 1000000ULL

static void size(void *ctx, int *rows, int *cols) {
    fake_screen *fs = ctx;
    *rows = fs->rows;
    *cols = fs->cols;
}

static void clear_screen(void *ctx) {
    fake_screen *fs = ctx;
    for (int r = 0; r < fs->rows; r++) {
        memset(fs->cells[r], ' ', (size_t)fs->cols);
        fs->cells[r][fs->cols] = '\0';
        fs->attrs[r] = MS_ATTR_NORMAL;
    }
}

static void put(void *ctx, int row, int col, int attr, const char *text) {
    fake_screen *fs = ctx;
    if (row < 0 || row >= fs->rows || col < 0 || col >= fs->cols) {
        return;
    }
    size_t room = (size_t)(fs->cols - col);
    size_t len = strlen(text);
    memcpy(fs->cells[row] + col, text, len < room ? len : room);
    fs->attrs[row] = attr;
}

static void present(void *ctx) {
    ((fake_screen *)ctx)->frames++;
}

static void advance(fake_screen *fs, int ms) {
    if (fs->fake != NULL && ms > 0) {
        ms_fake_advance(fs->fake, (uint64_t)ms * NS_PER_MS);
    }
}

static int read_key(void *ctx, int timeout_ms) {
    fake_screen *fs = ctx;
    fs->reads++;
    if (fs->key_next >= fs->key_count) {
        return 'q';
    }
    fake_key *next = &fs->keys[fs->key_next];
    if (next->wait_ms > timeout_ms) {
        advance(fs, timeout_ms);
        next->wait_ms -= timeout_ms;
        return MS_KEY_NONE;
    }
    advance(fs, next->wait_ms);
    fs->key_next++;
    return next->key;
}

void fake_screen_init(fake_screen *fs, int rows, int cols, ms_fake *fake) {
    memset(fs, 0, sizeof *fs);
    fs->rows = rows < FAKE_SCREEN_ROWS ? rows : FAKE_SCREEN_ROWS;
    fs->cols = cols < FAKE_SCREEN_COLS ? cols : FAKE_SCREEN_COLS;
    fs->fake = fake;
    clear_screen(fs);
}

ms_screen fake_screen_as(fake_screen *fs) {
    ms_screen screen = {.ctx = fs,
                        .size = size,
                        .clear = clear_screen,
                        .put = put,
                        .present = present,
                        .read_key = read_key};
    return screen;
}

void fake_screen_press(fake_screen *fs, int key, int wait_ms) {
    if (fs->key_count < FAKE_SCREEN_KEYS) {
        fs->keys[fs->key_count++] = (fake_key){key, wait_ms};
    }
}

int fake_screen_find(const fake_screen *fs, const char *needle) {
    for (int r = 0; r < fs->rows; r++) {
        if (strstr(fs->cells[r], needle) != NULL) {
            return r;
        }
    }
    return -1;
}
