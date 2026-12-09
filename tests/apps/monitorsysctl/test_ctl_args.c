/* Línea de órdenes de monitorsysctl. */
#include "apps/monitorsysctl/ctl_args.h"
#include "test.h"

static bool parse(int argc, const char **argv, ms_ctl_args *a, ms_error *err) {
    memset(err, 0, sizeof *err);
    return ms_ctl_parse_args(argc, (char **)argv, a, err);
}

static void test_commands(void) {
    ms_ctl_args a;
    ms_error err;
    const char *set[] = {"monitorsysctl", "-c", "/etc/x", "set", "cpu_pct_max", "90"};
    CHECK(parse(6, set, &a, &err));
    CHECK_EQ_INT(a.command, MS_CTL_SET);
    CHECK_STR(a.config_dir, "/etc/x");
    CHECK_STR(a.key, "cpu_pct_max");
    CHECK_STR(a.value, "90");
    const char *smtp[] = {"monitorsysctl", "smtp", "set"};
    CHECK(parse(3, smtp, &a, &err) && a.command == MS_CTL_SMTP_SET);
    const char *removed[] = {"monitorsysctl", "smtp", "show"}; /* ya no existe: usa show */
    CHECK(!parse(3, removed, &a, &err));
    const char *test[] = {"monitorsysctl", "test-email"};
    CHECK(parse(2, test, &a, &err) && a.command == MS_CTL_TEST_EMAIL);
    const char *del[] = {"monitorsysctl", "delete-rule", "usuario.ana"}; /* ya no existe */
    CHECK(!parse(3, del, &a, &err));
    const char *help[] = {"monitorsysctl", "--help"};
    CHECK(parse(2, help, &a, &err) && a.command == MS_CTL_HELP);
    const char *version[] = {"monitorsysctl", "-V"};
    CHECK(parse(2, version, &a, &err) && a.command == MS_CTL_VERSION);
}

static void test_errors(void) {
    ms_ctl_args a;
    ms_error err;
    const char *none[] = {"monitorsysctl"};
    CHECK(!parse(1, none, &a, &err));
    CHECK_CONTAINS(err.msg, "falta la orden");
    const char *few[] = {"monitorsysctl", "set", "cpu_pct_max"};
    CHECK(!parse(3, few, &a, &err));
    CHECK_CONTAINS(err.msg, "espera 2 argumento(s)");
    const char *unknown[] = {"monitorsysctl", "borrar"};
    CHECK(!parse(2, unknown, &a, &err));
    CHECK_CONTAINS(err.msg, "orden desconocida 'borrar'");
    const char *smtp[] = {"monitorsysctl", "smtp"};
    CHECK(!parse(2, smtp, &a, &err));
    const char *opt[] = {"monitorsysctl", "-c"};
    CHECK(!parse(2, opt, &a, &err));
    CHECK_CONTAINS(err.msg, "necesita un valor");
    CHECK_CONTAINS(ms_ctl_usage(), "test-email");
}

int main(void) {
    RUN_TEST(test_commands);
    RUN_TEST(test_errors);
    return ms_test_report("ctl_args");
}
