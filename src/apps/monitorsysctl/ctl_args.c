#include "apps/monitorsysctl/ctl_args.h"

#include <string.h>

#include "core/base/args.h"

static const char USAGE[] =
    "Uso: monitorsysctl [-c DIR] [-p RUTA] ORDEN [ARGUMENTOS]\n"
    "\n"
    "Administra monitorsys (solo root). Cada cambio se guarda de forma atómica y se\n"
    "pide al daemon que recargue la configuración sin reiniciarse.\n"
    "\n"
    "Órdenes:\n"
    "  show                         muestra la configuración (la contraseña nunca)\n"
    "  set CLAVE VALOR              cambia un valor, p. ej.:\n"
    "                                 set cpu_pct_max 90\n"
    "                                 set mem_mb_max 4096\n"
    "                                 set canales \"syslog, email\"\n"
    "                                 set excluir \"systemd, kthreadd\"\n"
    "                                 set mem_mb_max 0      (0 desactiva un umbral)\n"
    "  smtp set                     configura el correo; pide la contraseña sin eco\n"
    "  test-email                   envía un correo de prueba\n"
    "\n"
    "Opciones:\n"
    "  -c, --config-dir DIR   directorio de monitorsys.conf y smtp.conf\n"
    "  -p, --pid-file RUTA    archivo de PID del daemon\n"
    "  -h, --help             muestra esta ayuda\n"
    "  -V, --version          muestra la versión\n";

const char *ms_ctl_usage(void) {
    return USAGE;
}

typedef struct {
    const char *word;
    const char *word2; /* segunda palabra (smtp set) o NULL */
    ms_ctl_command command;
    int operands;      /* argumentos tras la orden */
} command_spec;

static const command_spec COMMANDS[] = {
    {"show", NULL, MS_CTL_SHOW, 0},
    {"set", NULL, MS_CTL_SET, 2},
    {"smtp", "set", MS_CTL_SMTP_SET, 0},
    {"test-email", NULL, MS_CTL_TEST_EMAIL, 0},
};

#define OPTIONS_DONE (-2) /* -h o -V: no hace falta orden */

/* Opciones globales antes de la orden. Devuelve el índice de la orden, -1 si
 * hay un error u OPTIONS_DONE. */
static int parse_options(int argc, char **argv, ms_ctl_args *out, ms_error *err) {
    int i = 1;
    for (; i < argc && argv[i][0] == '-'; i++) {
        if (ms_arg_is(argv[i], "-h", "--help") || ms_arg_is(argv[i], "-V", "--version")) {
            out->command = ms_arg_is(argv[i], "-h", "--help") ? MS_CTL_HELP : MS_CTL_VERSION;
            return OPTIONS_DONE;
        }
        const char **target = ms_arg_is(argv[i], "-c", "--config-dir") ? &out->config_dir
                              : ms_arg_is(argv[i], "-p", "--pid-file") ? &out->pid_file
                                                                        : NULL;
        if (target == NULL) {
            ms_error_set(err, 0, "opción desconocida '%s'", argv[i]);
            return -1;
        }
        if ((*target = ms_arg_value(argc, argv, &i, err)) == NULL) {
            return -1;
        }
    }
    return i;
}

static bool match_command(int argc, char **argv, int i, ms_ctl_args *out, ms_error *err) {
    for (size_t c = 0; c < sizeof COMMANDS / sizeof COMMANDS[0]; c++) {
        const command_spec *spec = &COMMANDS[c];
        if (strcmp(argv[i], spec->word) != 0 ||
            (spec->word2 != NULL && (i + 1 >= argc || strcmp(argv[i + 1], spec->word2) != 0))) {
            continue;
        }
        int first = i + (spec->word2 != NULL ? 2 : 1);
        if (argc - first != spec->operands) {
            ms_error_set(err, 0, "'%s%s%s' espera %d argumento(s)", spec->word,
                         spec->word2 ? " " : "", spec->word2 ? spec->word2 : "", spec->operands);
            return false;
        }
        out->command = spec->command;
        out->key = spec->operands >= 1 ? argv[first] : NULL;
        out->value = spec->operands >= 2 ? argv[first + 1] : NULL;
        return true;
    }
    ms_error_set(err, 0, "orden desconocida '%s'", argv[i]);
    return false;
}

bool ms_ctl_parse_args(int argc, char **argv, ms_ctl_args *out, ms_error *err) {
    memset(out, 0, sizeof *out);
    int i = parse_options(argc, argv, out, err);
    if (i == OPTIONS_DONE) {
        return true;
    }
    if (i < 0) {
        return false;
    }
    if (i >= argc) {
        ms_error_set(err, 0, "falta la orden");
        return false;
    }
    return match_command(argc, argv, i, out, err);
}
