#include "apps/monitorsys/keys.h"

#include "apps/monitorsys/screen.h"

#define FAR_AWAY 1000000L /* para Inicio y Fin */

static void finish_edit(ms_tui_state *st, ms_edit_result result) {
    if (result != MS_EDIT_ACCEPT) {
        return;
    }
    if (st->edit.target == MS_TUI_EDIT_USER) {
        ms_tui_model_set_user_filter(&st->model, st->edit.text);
    } else {
        ms_tui_model_set_text_filter(&st->model, st->edit.text);
    }
}

static bool handle_navigation(ms_tui_state *st, int key) {
    long page = st->page > 0 ? (long)st->page : 1;
    long delta = key == MS_KEY_UP || key == 'k'     ? -1
                 : key == MS_KEY_DOWN || key == 'j' ? 1
                 : key == MS_KEY_PGUP               ? -page
                 : key == MS_KEY_PGDN               ? page
                 : key == MS_KEY_HOME               ? -FAR_AWAY
                 : key == MS_KEY_END                ? FAR_AWAY
                                                    : 0;
    if (delta == 0) {
        return false;
    }
    ms_tui_model_move(&st->model, delta);
    return true;
}

static ms_tui_action handle_command(ms_tui_state *st, int key) {
    ms_tui_model *m = &st->model;
    switch (key) {
    case 'q':
    case 'Q':
    case MS_KEY_CTRL_C:
        return MS_TUI_QUIT;
    case 'c':
        ms_tui_model_sort_by(m, MS_SORT_CPU);
        break;
    case 'm':
        ms_tui_model_sort_by(m, MS_SORT_MEM);
        break;
    case 'p':
        ms_tui_model_sort_by(m, MS_SORT_PID);
        break;
    case 't':
        ms_tui_model_sort_by(m, MS_SORT_CPUTIME);
        break;
    case 'u':
        ms_line_edit_start(&st->edit, MS_TUI_EDIT_USER, "Usuario: ", m->user_filter);
        break;
    case '/':
        ms_line_edit_start(&st->edit, MS_TUI_EDIT_TEXT, "Texto: ", m->text_filter);
        break;
    case 'r':
        return MS_TUI_RELOAD;
    default:
        handle_navigation(st, key);
        break;
    }
    return MS_TUI_CONTINUE;
}

ms_tui_action ms_tui_handle_key(ms_tui_state *st, int key) {
    if (st->edit.active) {
        finish_edit(st, ms_line_edit_key(&st->edit, key));
        return MS_TUI_CONTINUE;
    }
    if (key != MS_KEY_RESIZE) {
        st->message[0] = '\0';
    }
    return handle_command(st, key);
}
