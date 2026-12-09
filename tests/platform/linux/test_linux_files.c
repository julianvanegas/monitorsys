/* Escritura atómica y comprobación de propietario y permisos del almacén de archivos Linux. */
#include <dirent.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "core/contract/platform.h"
#include "test.h"

static char dir[64];
static char path[128];

static bool is_root(void) {
    return geteuid() == 0;
}

static mode_t mode_of(const char *p) {
    struct stat st;
    return stat(p, &st) == 0 ? (st.st_mode & 07777) : 0;
}

static int entries_in_dir(void) {
    DIR *d = opendir(dir);
    int n = 0;
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        n += e->d_name[0] != '.';
    }
    if (d != NULL) {
        closedir(d);
    }
    return n;
}

static void test_atomic_write_sets_mode_and_leaves_no_temp(void) {
    ms_error err = {0};
    const char text[] = "servidor = smtp.example.com\n";
    CHECK(ms_file_write_atomic(path, text, strlen(text), MS_FILE_SECRET, &err));
    CHECK_EQ_INT(mode_of(path), 0600);
    CHECK_EQ_INT(entries_in_dir(), 1);

    CHECK(ms_file_write_atomic(path, "a = 1\n", 6, MS_FILE_PUBLIC, &err));
    CHECK_EQ_INT(mode_of(path), 0644);
    CHECK_EQ_INT(entries_in_dir(), 1);

    char *data = NULL;
    size_t len = 0;
    CHECK(ms_file_read(path, 1024, &data, &len, &err));
    CHECK_STR(data, "a = 1\n");
    CHECK_EQ_INT(len, 6);
    free(data);
}

static void test_write_into_missing_dir_fails_cleanly(void) {
    ms_error err = {0};
    CHECK(!ms_file_write_atomic("/nonexistent-dir/x.conf", "a", 1,
                                  MS_FILE_PUBLIC, &err));
    CHECK_CONTAINS(err.msg, "/nonexistent-dir/x.conf");
}

static void test_permission_checks(void) {
    ms_error err = {0};
    CHECK(ms_file_write_atomic(path, "x", 1, MS_FILE_SECRET, &err));
    if (!is_root()) {
        CHECK(!ms_file_check_secure(path, MS_FILE_SECRET, &err));
        CHECK_CONTAINS(err.msg, "pertenecer a root");
        return;
    }
    CHECK(ms_file_check_secure(path, MS_FILE_SECRET, &err));
    chmod(path, 0644); /* un secreto legible por otros debe rechazarse */
    CHECK(!ms_file_check_secure(path, MS_FILE_SECRET, &err));
    CHECK_CONTAINS(err.msg, "legible por otros usuarios");
    CHECK(ms_file_check_secure(path, MS_FILE_PUBLIC, &err));
    chmod(path, 0664);
    CHECK(!ms_file_check_secure(path, MS_FILE_PUBLIC, &err));
    CHECK_CONTAINS(err.msg, "modificable");
    chown(path, 1000, 0);
    chmod(path, 0600);
    CHECK(!ms_file_check_secure(path, MS_FILE_SECRET, &err));
    CHECK_CONTAINS(err.msg, "pertenecer a root");
    unlink(path);
}

static void test_symlinks_are_rejected(void) {
    char target[160];
    char link_path[160];
    snprintf(target, sizeof target, "%s/target", dir);
    snprintf(link_path, sizeof link_path, "%s/link", dir);
    ms_error err = {0};
    CHECK(ms_file_write_atomic(target, "x", 1, MS_FILE_SECRET, &err));
    CHECK(symlink(target, link_path) == 0);
    CHECK(!ms_file_check_secure(link_path, MS_FILE_SECRET, &err));
    char *data = NULL;
    size_t len;
    CHECK(!ms_file_read(link_path, 1024, &data, &len, &err));
    unlink(link_path);
    unlink(target);
}

static void test_read_limits(void) {
    ms_error err = {0};
    char *data = NULL;
    size_t len;
    CHECK(ms_file_write_atomic(path, "0123456789", 10, MS_FILE_PUBLIC, &err));
    CHECK(!ms_file_read(path, 9, &data, &len, &err));
    CHECK_CONTAINS(err.msg, "tamaño máximo");
    CHECK(ms_file_read(path, 10, &data, &len, &err));
    free(data);
    CHECK(!ms_file_read(dir, 10, &data, &len, &err));
    CHECK(!ms_file_read("/nonexistent", 10, &data, &len, &err));
    CHECK_CONTAINS(err.msg, "no se puede abrir");
    unlink(path);
}

int main(void) {
    snprintf(dir, sizeof dir, "/tmp/monitorsys-test-XXXXXX");
    if (mkdtemp(dir) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    snprintf(path, sizeof path, "%s/smtp.conf", dir);
    if (!ms_platform_init()) {
        return 1;
    }
    RUN_TEST(test_atomic_write_sets_mode_and_leaves_no_temp);
    RUN_TEST(test_write_into_missing_dir_fails_cleanly);
    RUN_TEST(test_permission_checks);
    RUN_TEST(test_symlinks_are_rejected);
    RUN_TEST(test_read_limits);
    ms_platform_shutdown();
    rmdir(dir);
    return ms_test_report("linux_files");
}
