#include "core/base/args.h"

#include <string.h>

bool ms_arg_is(const char *arg, const char *short_name, const char *long_name) {
    return strcmp(arg, short_name) == 0 || strcmp(arg, long_name) == 0;
}

const char *ms_arg_value(int argc, char **argv, int *i, ms_error *err) {
    if (*i + 1 >= argc || argv[*i + 1][0] == '\0') {
        ms_error_set(err, 0, "la opción '%s' necesita un valor", argv[*i]);
        return NULL;
    }
    return argv[++*i];
}
