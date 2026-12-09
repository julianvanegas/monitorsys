#include "core/base/escape.h"

void ms_escape_text(const char *src, char *dst, size_t size) {
    if (size == 0) {
        return;
    }
    size_t out = 0;
    for (; *src != '\0' && out + 2 < size; src++) {
        unsigned char c = (unsigned char)*src;
        if (c == '"' || c == '\\') {
            dst[out++] = '\\';
            dst[out++] = (char)c;
        } else if (c < 0x20 || c == 0x7f) {
            dst[out++] = '?';
        } else {
            dst[out++] = (char)c;
        }
    }
    dst[out] = '\0';
}
