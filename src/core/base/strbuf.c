#include "core/base/strbuf.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/base/buf.h"

void ms_strbuf_init(ms_strbuf *sb) {
    sb->data = NULL;
    sb->len = 0;
    sb->cap = 0;
    sb->failed = false;
}

void ms_strbuf_free(ms_strbuf *sb) {
    free(sb->data);
    ms_strbuf_init(sb);
}

void ms_secure_zero(void *ptr, size_t len) {
    volatile unsigned char *p = ptr;
    while (len-- > 0) {
        *p++ = 0;
    }
}

void ms_strbuf_wipe_free(ms_strbuf *sb) {
    if (sb->data != NULL) {
        ms_secure_zero(sb->data, sb->cap);
    }
    ms_strbuf_free(sb);
}

static bool reserve(ms_strbuf *sb, size_t extra) {
    if (sb->failed || extra > (size_t)-1 - sb->len - 1) {
        sb->failed = true;
        return false;
    }
    void *data = ms_buf_grow(sb->data, &sb->cap, sb->len + extra + 1, 1);
    if (data == NULL) {
        sb->failed = true;
        return false;
    }
    sb->data = data;
    return true;
}

bool ms_strbuf_append(ms_strbuf *sb, const char *text, size_t len) {
    if (!reserve(sb, len)) {
        return false;
    }
    memcpy(sb->data + sb->len, text, len);
    sb->len += len;
    sb->data[sb->len] = '\0';
    return true;
}

bool ms_strbuf_puts(ms_strbuf *sb, const char *text) {
    return ms_strbuf_append(sb, text, strlen(text));
}

bool ms_strbuf_printf(ms_strbuf *sb, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (needed < 0 || !reserve(sb, (size_t)needed)) {
        sb->failed = true;
        return false;
    }
    va_start(args, fmt);
    vsnprintf(sb->data + sb->len, (size_t)needed + 1, fmt, args);
    va_end(args);
    sb->len += (size_t)needed;
    return true;
}
