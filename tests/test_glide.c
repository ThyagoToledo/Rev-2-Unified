/* test_glide.c: offline checks of native/glide_logic.h (how the shown position of the partner moves between and past its samples).
 * Built a second time with -DGL_MODEL_BEFORE (straight run past the newest sample, snap back, fixed delay): that model must fail (tests/build.sh). */
#include <stdio.h>
#include "../native/glide_logic.h"

static int g_fail, g_checks;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static void test_ahead(void)
{
    CHECK(gl_ahead_ms(-5) == 0.0f && gl_ahead_ms(0) == 0.0f);
    float prev = 0, step = 1e9f;
    for (int t = 1; t <= GL_AHEAD_MAX_MS; t++) {   /* always forward, always slower, stopped at the end */
        float v = gl_ahead_ms(t), d = v - prev;
        CHECK(d > 0 && d <= step + 1e-3f && v <= (float)t);
        prev = v, step = d;
    }
    CHECK(step < 0.02f && prev == (float)GL_AHEAD_MAX_MS / 2);
    CHECK(gl_ahead_ms(5000) == prev);
    CHECK(gl_axis_runs_on(0) && !gl_axis_runs_on(1) && gl_axis_runs_on(2));
}

static void test_straight(void)
{
    CHECK(gl_straight(3, 3) && gl_straight(4, 4) && gl_straight(3, 4) && gl_straight(17, 17));
    CHECK(!gl_straight(3, 2) && !gl_straight(3, 0) && !gl_straight(2, 1));   /* the owner comes to a stop */
    CHECK(!gl_straight(3, 0x80000000u));
    for (uint32_t a = 55; a <= 85; a++) CHECK(gl_is_traversal(a) == (a != 84));
    CHECK(!gl_is_traversal(54) && !gl_is_traversal(86) && !gl_is_traversal(3) && !gl_is_traversal(0x80000000u) && !gl_is_traversal(100));
    /* a narrow gap (log 2026-12-29 18:28:11: the puppet stood 50 units above its owner in 103): it rides with its owner's samples too */
    for (uint32_t a = 0; a < 242; a++) CHECK(gl_rides_motion(a) == (gl_is_traversal(a) || (a >= 100 && a <= 107)));
    CHECK(!gl_straight(72, 72) && !gl_straight(3, 68) && !gl_straight(68, 3));
}

static void test_delay(void)
{
    gl_delay_t g = {0, 0};
    CHECK(gl_delay_ms(&g, 100) == 100);
    for (int i = 0; i < 200; i++) gl_delay_sample(&g, 100, 50 + (float)(i % 3) * 10);   /* a good link: unchanged */
    CHECK(gl_delay_ms(&g, 100) == 100);
    float prev = 100;
    for (int i = 0; i < 20; i++) {   /* one packet in four is 160 ms after its predecessor */
        gl_delay_sample(&g, 100, i % 4 ? 50 : 160);
        CHECK(g.cur >= prev - GL_DELAY_DOWN_MS - 1e-3f && g.cur - prev <= GL_DELAY_UP_MS + 1e-3f);
        prev = g.cur;
    }
    CHECK(g.cur > 160 && g.cur < 170);
    for (int i = 0; i < 100; i++) gl_delay_sample(&g, 100, i % 4 ? 50 : 160);
    CHECK(g.cur > 160 && g.cur < 170);
    gl_delay_t was = g;
    gl_delay_sample(&g, 100, 20000);   /* the partner's loading screen is not jitter */
    CHECK(g.cur <= was.cur);
    gl_delay_sample(&g, 100, NAN);
    CHECK(g.cur > 100 && g.cur <= was.cur);
    for (int i = 0; i < 1000; i++) gl_delay_sample(&g, 100, 50);
    CHECK(gl_delay_ms(&g, 100) == 100);
    for (int i = 0; i < 500; i++) gl_delay_sample(&g, 100, 480);
    CHECK(g.cur == GL_DELAY_MAX_MS);
    gl_delay_t h = {0, 0};   /* REV2_NET_INTERP above the limit stays what the player asked for */
    for (int i = 0; i < 100; i++) gl_delay_sample(&h, 400, 300);
    CHECK(gl_delay_ms(&h, 400) == 400);
}

static void test_err(void)
{
    float a[3] = {10, 0, 0}, b[3] = {4, 0, 3}, e[3];
    CHECK(gl_err_make(e, a, b, 0) && e[0] == 6 && e[2] == -3);
    CHECK(gl_err_left(0) == 1.0f && gl_err_left(-20) == 1.0f && gl_err_left(80) > 0.36f && gl_err_left(80) < 0.38f && gl_err_left(5000) == 0.0f);
    CHECK(!gl_err_make(e, a, b, 1) && e[0] == 0 && e[2] == 0);   /* a teleport is not smoothed */
    float far_[3] = {600, 0, 0}, bad[3] = {NAN, 0, 0};
    CHECK(!gl_err_make(e, far_, b, 0) && e[0] == 0);
    CHECK(!gl_err_make(e, bad, b, 0) && e[0] == 0);
}

int main(void)
{
    test_ahead();
    test_straight();
    test_delay();
    test_err();
    printf("test_glide: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
