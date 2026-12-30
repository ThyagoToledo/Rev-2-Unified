/* test_aimpt.c: the partner's lantern light (native/aimpt_logic.h) */
#include <stdio.h>
#include "../native/aimpt_logic.h"
static int g_fail, g_n;
#define CHECK(c) do { g_n++; if (!(c)) g_fail++, printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } while (0)
static const float O[3] = {-5000.0f, 1600.0f, -19000.0f};
static void at(float deg, float *p)
{
    float r = deg * 0.01745329f;
    p[0] = O[0] + 300000.0f * sinf(r), p[1] = 1700.0f, p[2] = O[2] + 300000.0f * cosf(r);
}
static float deg(const float *p) { return atan2f(p[0] - O[0], p[2] - O[2]) / 0.01745329f; }

int main(void)
{
    ap_t a = {0};
    float p[3], o[3];
    at(30, p);
    CHECK(ap_step(&a, O, p, 0.0f, o) && fabsf(deg(o) - 30) < 0.01f);   /* the first one as it is */
    /* a steady turn of 90 degrees/s seen at 60 fps with a sample every 45 ms (a few ms early or late): even steps, never back, less than 90 ms behind */
    for (int fps = 30; fps <= 144; fps += 38) {
        memset(&a, 0, sizeof a);
        float dt = 1.0f / (float)fps, t = 0, next = 0, last = 0, shown_t = 0, lo = 1e9f, hi = -1e9f, lag = 0;
        static const float jit[4] = {0, 0.006f, -0.005f, 0.003f};
        int k = 0;
        for (int f = 0; f < 3 * fps; f++, t += dt) {
            while (t >= next) shown_t = 0.045f * (float)k, k++, next = 0.045f * (float)k + jit[k & 3];
            at(90.0f * shown_t - 100.0f, p);
            CHECK(ap_step(&a, O, p, dt, o));
            float g = deg(o), v = (g - last) / dt;
            if (t > 0.5f) lo = fminf(lo, v), hi = fmaxf(hi, v), lag = fmaxf(lag, 90.0f * t - 100.0f - g);
            last = g;
        }
        CHECK(lo > 45.0f && hi < 130.0f);
        CHECK(lag < 90.0f * 0.125f);
    }
    /* it arrives and stands still there */
    at(10, p);
    memset(&a, 0, sizeof a), ap_step(&a, O, p, 0, o);
    at(50, p);
    for (int f = 0; f < 15; f++) ap_step(&a, O, p, 0.016f, o);
    CHECK(fabsf(deg(o) - 50) < 0.1f);
    /* asked twice in one frame: the same point */
    float o2[3];
    ap_step(&a, O, p, 0.0f, o2);
    CHECK(fabsf(o2[0] - o[0]) < 1.0f && fabsf(o2[2] - o[2]) < 1.0f);
    /* a pause: no sweep from the old direction; straight behind: no way through the character */
    at(-120, p), ap_step(&a, O, p, 1.0f, o);
    CHECK(fabsf(deg(o) + 120) < 0.1f);
    at(60, p);
    for (int f = 0; f < 20; f++) {
        ap_step(&a, O, p, 0.016f, o);
        CHECK(fabsf(o[0] - O[0]) + fabsf(o[2] - O[2]) > 200000.0f);
    }
    CHECK(fabsf(deg(o) - 60) < 0.1f);
    CHECK(!ap_step(&a, O, O, 0.016f, o) && !a.have);
    printf("test_aimpt: %d checks, %d failed\n", g_n, g_fail);
    return g_fail != 0;
}
