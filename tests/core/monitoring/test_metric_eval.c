#include "core/contract/types.h"
#include "core/monitoring/metric_eval.h"
#include "test.h"

#define SEC MS_NS_PER_SEC

typedef struct {
    ms_metric_state state;
    ms_metric_input in;
} fixture;

static fixture make(double limit, uint64_t sustain_s, uint64_t cooldown_s, double hyst) {
    fixture f;
    ms_metric_state_init(&f.state);
    memset(&f.in, 0, sizeof f.in);
    f.in.limit = limit;
    f.in.sustain_ns = sustain_s * SEC;
    f.in.cooldown_ns = cooldown_s * SEC;
    f.in.hysteresis_pct = hyst;
    return f;
}

/* Mide `value` en el instante t (segundos); la ventana son los 2 s anteriores. */
static bool feed(fixture *f, double value, uint64_t t) {
    f->in.value = value;
    f->in.now_ns = t * SEC;
    f->in.window_start_ns = (t - 2) * SEC;
    return ms_metric_step(&f->state, &f->in);
}

static void test_sustain_required(void) {
    fixture f = make(80, 30, 600, 10);
    int fired = 0;
    for (uint64_t t = 2; t <= 28; t += 2) {
        fired += feed(&f, 100, t);
    }
    CHECK_EQ_INT(fired, 0);   /* por encima desde t = 0 (primera ventana), solo 28 s */
    CHECK(feed(&f, 100, 30)); /* 30 s por encima */
}

static void test_dip_resets_sustain(void) {
    fixture f = make(80, 10, 0, 10);
    CHECK(!feed(&f, 100, 2));
    CHECK(!feed(&f, 100, 8));
    CHECK(!feed(&f, 50, 10));
    CHECK(!feed(&f, 100, 12));
    CHECK(!feed(&f, 100, 18));
    CHECK(feed(&f, 100, 20));
}

static void test_equal_to_limit_is_not_exceeding(void) {
    fixture f = make(80, 0, 0, 10);
    CHECK(!feed(&f, 80, 2));
    CHECK(feed(&f, 80.01, 4));
}

static void test_cooldown_blocks_repeat_after_rearm(void) {
    fixture f = make(80, 0, 600, 10);
    CHECK(feed(&f, 100, 2));
    CHECK(!feed(&f, 10, 4));    /* rearmada */
    CHECK(!feed(&f, 100, 100)); /* pero aún en cooldown */
    CHECK(!feed(&f, 10, 700));
    CHECK(feed(&f, 100, 702));
}

static void test_hysteresis_relative(void) {
    fixture f = make(80, 0, 0, 10);  /* se rearma por debajo de 72 */
    CHECK(feed(&f, 100, 2));
    CHECK(!feed(&f, 75, 4));
    CHECK(!feed(&f, 100, 6));
    CHECK(!feed(&f, 72, 8)); /* justo el nivel de rearme no rearma */
    CHECK(!feed(&f, 100, 10));
    CHECK(!feed(&f, 65, 12));
    CHECK(feed(&f, 100, 14));
}

static void test_continuous_excess_alerts_once(void) {
    fixture f = make(80, 30, 600, 10);
    int fired = 0;
    for (uint64_t t = 2; t <= 1800; t += 2) {
        fired += feed(&f, 100, t);
    }
    CHECK_EQ_INT(fired, 1);
}

static void test_one_shot_never_rearms(void) {
    fixture f = make(10, 0, 0, 10);
    f.in.one_shot = true;
    CHECK(feed(&f, 20, 2));
    CHECK(!feed(&f, 0, 4));
    CHECK(!feed(&f, 20, 6));
}

int main(void) {
    RUN_TEST(test_sustain_required);
    RUN_TEST(test_dip_resets_sustain);
    RUN_TEST(test_equal_to_limit_is_not_exceeding);
    RUN_TEST(test_cooldown_blocks_repeat_after_rearm);
    RUN_TEST(test_hysteresis_relative);
    RUN_TEST(test_continuous_excess_alerts_once);
    RUN_TEST(test_one_shot_never_rearms);
    return ms_test_report("metric_eval");
}
