/*
 * test_wrec_prio.c: unit tests for native/wrec_prio.h (O6 delta & distance priority).
 * Author: ThyagoToledo
 */
#include <stdio.h>
#include "../native/wrec_prio.h"

static int g_checks, g_fails;
#define CHECK(expr) do { \
    g_checks++; \
    if (!(expr)) { \
        g_fails++; \
        printf("FAIL line %d: %s\n", __LINE__, #expr); \
    } \
} while (0)

int main(void)
{
    float p0[3] = {0.0f, 0.0f, 0.0f};
    float p1[3] = {100.0f, 0.0f, 0.0f};
    float near_e[3] = {1500.0f, 0.0f, 0.0f};
    float far_e[3] = {5000.0f, 0.0f, 0.0f};
    float far_e_jitter[3] = {5001.5f, 0.0f, 0.0f};
    float far_e_moved[3] = {5010.0f, 0.0f, 0.0f};

    /* Distance checks */
    CHECK(wrec_is_near_any(near_e, p0, 1, p1, 1) == 1);
    CHECK(wrec_is_near_any(far_e, p0, 1, p1, 1) == 0);
    CHECK(wrec_is_near_any(far_e, p0, 0, p1, 0) == 1); /* fail safe */

    /* First sighting always sends */
    wrec_snap_t s = {0};
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 2, 0, 255, 0, 1000) == 1);
    wrec_snap_store(&s, 100, 1, 0, far_e, 500, 2, 0, 255, 1000);

    /* The batches are unreliable: a change is repeated in the next two ticks */
    for (uint32_t k = 1; k <= 2; k++) {
        CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 2, 0, 255, 0, 1000) == 1);
        wrec_snap_store(&s, 100, 1, 0, far_e, 500, 2, 0, 255, 1000);
    }

    /* Distant idle enemy with sub-epsilon jitter is skipped within refresh window */
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e_jitter, 500, 2, 0, 255, 0, 1200) == 0);
    /* Periodic keepalive triggers at WREC_PRIO_REFRESH_MS */
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 2, 0, 255, 0, 1000 + WREC_PRIO_REFRESH_MS) == 1);
    /* Discrete change (hp / action / target / pstate) sends immediately */
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 450, 2, 0, 255, 0, 1100) == 1);
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 7, 0, 255, 0, 1100) == 1);
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 2, 1, 255, 0, 1100) == 1);
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 2, 0, 1, 0, 1100) == 1);
    /* Meaningful move sends immediately */
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e_moved, 500, 2, 0, 255, 0, 1100) == 1);
    /* Near enemy always sends at full tick rate */
    CHECK(wrec_should_send_delta(&s, 100, 1, 0, far_e, 500, 2, 0, 255, 1, 1050) == 1);
    /* Different LayoutID in reused slot always sends */
    CHECK(wrec_should_send_delta(&s, 100, 2, 0, far_e, 500, 2, 0, 255, 0, 1050) == 1);

    printf("wrec_prio: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
