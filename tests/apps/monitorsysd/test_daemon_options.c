/* Opciones de línea de órdenes de monitorsysd. */
#include "apps/monitorsysd/options.h"
#include "test.h"

static ms_daemon_opt_result parse(int argc, const char **argv, ms_daemon_options *opts,
                                  ms_error *err) {
    memset(err, 0, sizeof *err);
    return ms_daemon_parse_args(argc, (char **)argv, opts, err);
}

static void test_defaults_and_values(void) {
    ms_daemon_options o;
    ms_error err;
    const char *none[] = {"monitorsysd"};
    CHECK_EQ_INT(parse(1, none, &o, &err), MS_DAEMON_OPT_RUN);
    CHECK(o.config_dir == NULL && o.pid_file == NULL);
    const char *all[] = {"monitorsysd", "-c", "/etc/x", "--pid-file", "/run/x.pid"};
    CHECK_EQ_INT(parse(5, all, &o, &err), MS_DAEMON_OPT_RUN);
    CHECK_STR(o.config_dir, "/etc/x");
    CHECK_STR(o.pid_file, "/run/x.pid");
}

static void test_help_version_and_errors(void) {
    ms_daemon_options o;
    ms_error err;
    const char *help[] = {"monitorsysd", "--help"};
    CHECK_EQ_INT(parse(2, help, &o, &err), MS_DAEMON_OPT_HELP);
    const char *version[] = {"monitorsysd", "-V"};
    CHECK_EQ_INT(parse(2, version, &o, &err), MS_DAEMON_OPT_VERSION);
    const char *unknown[] = {"monitorsysd", "--foo"};
    CHECK_EQ_INT(parse(2, unknown, &o, &err), MS_DAEMON_OPT_ERROR);
    CHECK_CONTAINS(err.msg, "'--foo'");
    const char *missing[] = {"monitorsysd", "--config-dir"};
    CHECK_EQ_INT(parse(2, missing, &o, &err), MS_DAEMON_OPT_ERROR);
    CHECK_CONTAINS(err.msg, "necesita un valor");
    CHECK_CONTAINS(ms_daemon_usage(), "SIGHUP");
}

int main(void) {
    RUN_TEST(test_defaults_and_values);
    RUN_TEST(test_help_version_and_errors);
    return ms_test_report("daemon_options");
}
