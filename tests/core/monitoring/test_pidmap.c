#include "core/monitoring/pidmap.h"
#include "test.h"

static ms_proc_key key(int32_t pid, uint64_t start) {
    ms_proc_key k = {pid, start};
    return k;
}

static void test_put_get(void) {
    ms_pidmap map;
    ms_pidmap_init(&map);
    CHECK(ms_pidmap_reset(&map, 4));
    CHECK(ms_pidmap_put(&map, key(10, 100), 1));
    CHECK(ms_pidmap_put(&map, key(10, 200), 2)); /* mismo PID, distinto inicio */
    uint32_t v = 0;
    CHECK(ms_pidmap_get(&map, key(10, 100), &v) && v == 1);
    CHECK(ms_pidmap_get(&map, key(10, 200), &v) && v == 2);
    CHECK(!ms_pidmap_get(&map, key(11, 100), &v));
    CHECK(ms_pidmap_put(&map, key(10, 100), 7));
    CHECK(ms_pidmap_get(&map, key(10, 100), &v) && v == 7);
    CHECK_EQ_INT(map.count, 2);
    ms_pidmap_free(&map);
}

static void test_many_keys_and_reset(void) {
    ms_pidmap map;
    ms_pidmap_init(&map);
    CHECK(ms_pidmap_reset(&map, 5000));
    for (int32_t i = 0; i < 5000; i++) {
        CHECK(ms_pidmap_put(&map, key(i, (uint64_t)i * 3), (uint32_t)i));
    }
    uint32_t v = 0;
    for (int32_t i = 0; i < 5000; i += 7) {
        CHECK(ms_pidmap_get(&map, key(i, (uint64_t)i * 3), &v) && v == (uint32_t)i);
    }
    CHECK(ms_pidmap_reset(&map, 10));
    CHECK(!ms_pidmap_get(&map, key(7, 21), &v));
    CHECK_EQ_INT(map.count, 0);
    ms_pidmap_free(&map);
}

static void test_empty_map(void) {
    ms_pidmap map;
    ms_pidmap_init(&map);
    uint32_t v;
    CHECK(!ms_pidmap_get(&map, key(1, 1), &v));
    CHECK(!ms_pidmap_put(&map, key(1, 1), 1));
    ms_pidmap_free(&map);
}

int main(void) {
    RUN_TEST(test_put_get);
    RUN_TEST(test_many_keys_and_reset);
    RUN_TEST(test_empty_map);
    return ms_test_report("pidmap");
}
