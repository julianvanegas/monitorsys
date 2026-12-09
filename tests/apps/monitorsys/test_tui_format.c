/* Formatos de la TUI, saneado para la terminal y editor de línea. */
#include "apps/monitorsys/format.h"
#include "apps/monitorsys/line_edit.h"
#include "apps/monitorsys/screen.h"
#include "core/contract/types.h"
#include "core/monitoring/evaluator.h"
#include "test.h"

static void test_bytes_and_cputime(void) {
    char buf[32];
    ms_fmt_bytes(500ULL * MS_BYTES_PER_MB, buf, sizeof buf);
    CHECK_STR(buf, "500.0M"); /* 500 MB se muestran sin redondeo apreciable */
    ms_fmt_bytes(512 * 1024, buf, sizeof buf);
    CHECK_STR(buf, "0.5M");
    ms_fmt_bytes(4ULL * 1024 * MS_BYTES_PER_MB, buf, sizeof buf);
    CHECK_STR(buf, "4096.0M");
    ms_fmt_bytes(16ULL * 1024 * MS_BYTES_PER_MB, buf, sizeof buf);
    CHECK_STR(buf, "16.00G");
    ms_fmt_cputime(83 * MS_NS_PER_SEC + 450000000ULL, buf, sizeof buf);
    CHECK_STR(buf, "1:23.45");
    ms_fmt_cputime(3723 * MS_NS_PER_SEC, buf, sizeof buf);
    CHECK_STR(buf, "1:02:03");
}

static void test_exceeding_labels(void) {
    char buf[32];
    uint8_t all = MS_METRIC_MASK(MS_METRIC_CPU) | MS_METRIC_MASK(MS_METRIC_MEM) |
                  MS_METRIC_MASK(MS_METRIC_CPUTIME);
    ms_fmt_exceeding(all, MS_METRIC_MASK(MS_METRIC_CPU), buf, sizeof buf);
    CHECK_STR(buf, "CPU! MEM TCPU");
    ms_fmt_exceeding(0, 0, buf, sizeof buf);
    CHECK_STR(buf, "");
}

static void test_sanitize_blocks_escape_sequences(void) {
    char buf[64];
    ms_tui_sanitize("evil\x1b[2J\x1b]0;titulo\x07", buf, sizeof buf);
    CHECK(strchr(buf, 0x1b) == NULL && strchr(buf, 0x07) == NULL);
    CHECK_STR(buf, "evil?[2J?]0;titulo?");
    ms_tui_sanitize("añb", buf, 3); /* "a" + medio "ñ" no caben: se corta antes */
    CHECK_STR(buf, "a");
    size_t cols;
    CHECK_EQ_INT(ms_utf8_fit("ñandú", 3, &cols), 4); /* "ñan" = 4 bytes, 3 columnas */
    CHECK_EQ_INT(cols, 3);
    CHECK_EQ_INT(ms_utf8_fit("ab", 10, &cols), 2);
    CHECK_EQ_INT(cols, 2);
}

static void test_line_edit(void) {
    ms_line_edit e;
    ms_line_edit_start(&e, 1, "Usuario: ", "an");
    CHECK_EQ_INT(ms_line_edit_key(&e, 'a'), MS_EDIT_CONTINUE);
    CHECK_STR(e.text, "ana");
    ms_line_edit_key(&e, 0xc3);
    ms_line_edit_key(&e, 0xb1); /* "ñ" en UTF-8 */
    ms_line_edit_key(&e, MS_KEY_BACKSPACE);
    CHECK_STR(e.text, "ana"); /* borra el carácter entero */
    ms_line_edit_key(&e, 0x01); /* control: se ignora */
    CHECK_STR(e.text, "ana");
    CHECK_EQ_INT(ms_line_edit_key(&e, MS_KEY_ENTER), MS_EDIT_ACCEPT);
    CHECK(!e.active);
    ms_line_edit_start(&e, 1, "x", "");
    CHECK_EQ_INT(ms_line_edit_key(&e, MS_KEY_ESC), MS_EDIT_CANCEL);
    for (int i = 0; i < 200; i++) {
        ms_line_edit_key(&e, 'z');
    }
    CHECK_EQ_INT(e.len, MS_LINE_EDIT_MAX - 1);
}

int main(void) {
    RUN_TEST(test_bytes_and_cputime);
    RUN_TEST(test_exceeding_labels);
    RUN_TEST(test_sanitize_blocks_escape_sequences);
    RUN_TEST(test_line_edit);
    return ms_test_report("tui_format");
}
