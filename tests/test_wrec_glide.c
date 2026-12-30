/* The glide of the enemy replicas (native/wrec_glide.h): a walk at an even speed, seen by a 60 fps guest. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "../native/wrec_glide.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

/* share of the frames in which the replica stands though the host's enemy walks, in percent; *lag = the mean distance behind, in ms of walking */
static double walk(int jitter, int fps, float *lag, int *units)
{
    enum { N = 1200 };
    static double at[N];
    srand(7);
    for (int i = 0; i < N; i++) {
        at[i] = i * 66.7 + 40 + (jitter ? rand() % (jitter + 1) : 0);
        if (i && at[i] < at[i - 1]) at[i] = at[i - 1];
    }
    wg_t g = {0};
    double x = 0, step = 0, left = 0, sum = 0;
    int next = 0, still = 0, frames = 0, behind = 0;
    for (double t = 0; next < N; t += 1000.0 / fps) {
        while (next < N && at[next] <= t) {
            wg_batch(&g, (unsigned)t);
            left = wg_units(&g), step = (next * 66.7 - x) / left, next++;
        }
        double dt = 60.0 / fps, was = x;
        if (left > 0) x += step * (dt < left ? dt : left), left -= dt;
        if (next > 100) frames++, still += fabs(x - was) < 1e-6, sum += t - x, behind++;
    }
    *lag = (float)(sum / behind), *units = wg_units(&g);
    return 100.0 * still / frames;
}

int main(void)
{
    float lag;
    int units;
    for (int fps = 30; fps <= 120; fps *= 2)
        for (int j = 0; j <= 30; j += 15) {
            double s = walk(j, fps, &lag, &units);
            printf("%d fps, jitter %d ms: stands %.1f%% of the frames, %.0f ms behind, glide %d\n", fps, j, s, lag, units);
            CHECK(s < 4.0);
            CHECK(lag < 160.0f);
        }
    wg_t g = {0};
    for (unsigned i = 0; i < 100; i++) wg_batch(&g, i * 67), wg_batch(&g, i * 67 + 1);
    CHECK(wg_units(&g) == WG_UNITS);          /* an even connection: as before; the second batch of a tick is no gap */
    wg_batch(&g, 100 * 67 + 5000);
    CHECK(wg_units(&g) == WG_UNITS);          /* a pause says nothing about the connection */
    for (unsigned i = 0, t = 20000; i < 50; i++, t += i & 1 ? 110 : 24) wg_batch(&g, t);
    CHECK(wg_units(&g) >= 6);
    for (unsigned i = 0; i < 200; i++) wg_batch(&g, 90000 + i * 67);
    CHECK(wg_units(&g) == WG_UNITS);          /* and it comes back */
    printf("test_wrec_glide: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
