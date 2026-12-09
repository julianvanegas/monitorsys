#include "apps/monitorsys/line_edit.h"

#include "apps/monitorsys/screen.h"
#include "core/base/str.h"

void ms_line_edit_start(ms_line_edit *edit, int target, const char *prompt, const char *initial) {
    edit->active = true;
    edit->target = target;
    edit->prompt = prompt;
    edit->len = ms_strlcpy(edit->text, initial, sizeof edit->text);
    if (edit->len >= sizeof edit->text) {
        edit->len = sizeof edit->text - 1;
    }
}

static void erase_last_char(ms_line_edit *edit) {
    while (edit->len > 0 && ((unsigned char)edit->text[edit->len - 1] & 0xC0) == 0x80) {
        edit->len--; /* bytes de continuación UTF-8 */
    }
    if (edit->len > 0) {
        edit->len--;
    }
    edit->text[edit->len] = '\0';
}

ms_edit_result ms_line_edit_key(ms_line_edit *edit, int key) {
    switch (key) {
    case MS_KEY_ENTER:
        edit->active = false;
        return MS_EDIT_ACCEPT;
    case MS_KEY_ESC:
        edit->active = false;
        return MS_EDIT_CANCEL;
    case MS_KEY_BACKSPACE:
        erase_last_char(edit);
        return MS_EDIT_CONTINUE;
    default:
        break;
    }
    bool printable = (key >= 0x20 && key < 0x7f) || (key >= 0x80 && key <= 0xff);
    if (printable && edit->len + 1 < sizeof edit->text) {
        edit->text[edit->len++] = (char)key;
        edit->text[edit->len] = '\0';
    }
    return MS_EDIT_CONTINUE;
}
