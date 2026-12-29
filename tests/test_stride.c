/* test_stride.c: offline checks of native/stride_logic.h (the puppet's walk) and of the stride byte in STATE.
 * Built a second time with -DSD_MODEL_BEFORE (nothing feeds the record byte: the puppet slid in its idle pose): that model must fail (tests/build.sh). */
#include <stdio.h>
#include <string.h>
#include "../native/coop_proto.h"
#include "../native/stride_logic.h"

static int g_fail, g_checks;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static void test_receiver(void)
{
    /* the playtest: owner in action 3, move 255, the byte 0 */
    CHECK(sd_next(0, 3, SD_RUN, 1.0f, 0) == SD_RUN);
    CHECK(sd_next(0, 3, SD_WALK, 1.0f, 0) == SD_WALK);
    CHECK(sd_next(0, 3, SD_HURT, 1.0f, 0) == SD_HURT);
    CHECK(sd_next(SD_RUN, 3, SD_WALK, 1.0f, 0) == SD_WALK);
    CHECK(sd_next(0, 4, SD_WALK, 1.0f, 0) == SD_WALK);
    /* an older partner sends 0: the blend decides */
    CHECK(sd_next(0, 3, 0, 1.0f, 0) == SD_RUN);
    CHECK(sd_next(0, 3, 0, 0.3f, 0) == SD_WALK);
    CHECK(sd_next(0, 3, 0, 0.0f, 0) == SD_IDLE);
    /* the owner stops, or starts any other action, or the puppet is not driven: no walking on the spot */
    static const uint32_t other[] = {0, 1, 2, 17, 22, 69, 127, 0x80000000u};
    for (unsigned i = 0; i < sizeof other / sizeof other[0]; i++)
        for (uint8_t s = SD_WALK; s <= SD_HURT; s++) CHECK(sd_next(s, other[i], s, 1.0f, 0) == SD_IDLE);
    CHECK(sd_next(SD_RUN, 3, SD_RUN, 1.0f, 1) == SD_IDLE);
    CHECK(sd_next(0, 3, SD_RUN, 1.0f, 1) == SD_IDLE);
    /* the aim values are the engine's */
    CHECK(sd_next(SD_AIM_STILL, 17, 0, 0.0f, 0) == SD_AIM_STILL);
    CHECK(sd_next(SD_AIM_STILL, 0, 0, 0.0f, 1) == SD_AIM_STILL);
    CHECK(sd_next(SD_AIM_MOVE, 17, 0, 0.0f, 0) == SD_AIM_STILL);
    /* a garbage byte from the wire never reaches the engine */
    for (unsigned n = 0; n < 256; n++) {
        uint8_t v = sd_next(0, 3, (uint8_t)n, 1.0f, 0);
        CHECK(v == SD_WALK || v == SD_RUN || v == SD_HURT || v == SD_DASH || v == SD_SPRINT);
    }
}

/* the fast run: the owner's classes 10 / 11 / 13 reach the puppet, and never stay in the record after it */
static void test_dash(void)
{
    static const uint8_t fast[] = {SD_DASH, SD_SPRINT};
    CHECK(sd_wire(10) == 11 && sd_wire(11) == 11 && sd_wire(13) == 13);
    CHECK(sd_wire(12) == 0 && sd_wire(14) == 0 && sd_wire(0x10B) == 0);
    for (unsigned i = 0; i < 2; i++) {
        uint8_t v = fast[i];
        CHECK(sd_next(SD_RUN, 3, v, 1.0f, 0) == v);
        CHECK(sd_next(0, 4, v, 0.3f, 0) == v);
        CHECK(sd_next(v, 3, SD_RUN, 1.0f, 0) == SD_RUN);
        CHECK(sd_next(v, 3, 0, 0.0f, 0) == SD_IDLE);   /* the owner stops */
        CHECK(sd_next(v, 17, v, 1.0f, 0) == SD_IDLE);  /* another action */
        CHECK(sd_next(v, 3, v, 1.0f, 1) == SD_IDLE);   /* blocked or expired */
        CHECK(sd_next(v, 0, 0, 0.0f, 1) == SD_IDLE);
        /* an older receiver takes only 7..9 from the wire, so it keeps the trot it shows today */
        CHECK(v < SD_WALK || v > SD_HURT);
        cp_msg a, b;
        uint8_t buf[256];
        memset(&a, 0, sizeof a);
        a.type = CP_STATE, a.u.state.action = 3, a.u.state.stride = v;
        size_t n = cp_encode(&a, buf, sizeof buf);
        CHECK(n == 60 && cp_decode(buf, n, &b) && b.u.state.stride == v);
    }
}

static void test_wire(void)
{
    CHECK(sd_wire(7) == 7 && sd_wire(8) == 8 && sd_wire(9) == 9);
    CHECK(sd_wire(0) == 0 && sd_wire(6) == 0 && sd_wire(0x10) == 0 && sd_wire(0x107) == 0);
    cp_msg a, b;
    uint8_t with[256], without[256];
    memset(&a, 0, sizeof a);
    a.type = CP_STATE, a.u.state.action = 3, a.u.state.move = 255, a.u.state.elev = -500, a.u.state.aimp = 77;
    size_t n0 = cp_encode(&a, without, sizeof without);
    a.u.state.stride = SD_RUN;
    size_t n1 = cp_encode(&a, with, sizeof with);
    int diff = 0;
    for (size_t i = 0; i < n1 && n0 == n1; i++) diff += with[i] != without[i];
    CHECK(n0 == 60 && n1 == 60 && diff == 1);   /* the byte that was always 0: older peers read the same packet */
    CHECK(cp_decode(with, n1, &b) && b.u.state.stride == SD_RUN && b.u.state.move == 255 && b.u.state.elev == -500 && b.u.state.aimp == 77);
    CHECK(cp_decode(without, n0, &b) && b.u.state.stride == 0);
}

/* the engine's choice (0x6FBE4A): the sector of direction - yaw. 0 = forward, 1 = left / right (+), 2 = back, 3 = the other side */
static int sector(float dir, float yaw)
{
    return ((int)floorf((remainderf(dir - yaw, 360.0f) + 45.0f + 360.0f) / 90.0f)) & 3;
}

static void test_direction(void)
{
    /* the owner turns and walks every way; the puppet starts with a stale side step */
    float dir = 90.0f;
    for (int yaw = -180; yaw < 180; yaw += 15)
        for (int side = 0; side < 4; side++)
            for (int aim = -30; aim <= 30; aim += 30) {
                float want = remainderf((float)(yaw + side * 90), 360.0f);
                int16_t elev = (int16_t)(remainderf(want - (float)aim, 360.0f) * 100.0f);
                dir = sd_next_dir(dir, (float)aim, (float)elev / 100.0f);
                CHECK(sector(dir, (float)yaw) == side);
                CHECK(dir >= -180.0f && dir <= 180.0f);
            }
    /* garbage from the wire keeps the last direction */
    CHECK(sd_next_dir(12.0f, NAN, 0.0f) == 12.0f);
    CHECK(sd_next_dir(12.0f, INFINITY, 0.0f) == 12.0f);
    CHECK(sd_next_dir(12.0f, 1e30f, 0.0f) == 12.0f);
}

/* the engine's controller in the dash (0x727062: start -> continuous run past [sPlayer+0x104]; its own counter needs the stick bit a campaign puppet never has) */
static void test_dash_time(void)
{
    const float frame = 1.0f / 60.0f, need = 0.4f;
    float t = 0;
    uint32_t state = 8, cls = SD_DASH_START;
    int frames = 0;
    for (; frames < 120 && state == 8; frames++) {
        t = sd_next_dash_t(t, state, cls, SD_DASH, 0, frame);
        if (t >= need) state = 9, cls = SD_DASH;
    }
    CHECK(state == 9 && frames >= 23 && frames <= 26);
    CHECK(sd_next_dash_t(t, 9, SD_DASH, SD_DASH, 0, frame) > t);          /* counted on: the run stop needs it */
    CHECK(sd_next_dash_t(0.1f, 8, SD_DASH_START, SD_DASH, 1, frame) == 0.1f);   /* the engine counts itself (Raid): not twice */
    CHECK(sd_next_dash_t(0.1f, 8, SD_DASH_START, SD_RUN, 0, frame) == 0.1f);    /* the owner trots */
    CHECK(sd_next_dash_t(0.1f, 8, SD_DASH_START, 0, 0, frame) == 0.1f);
    CHECK(sd_next_dash_t(0.1f, 0, SD_DASH, SD_DASH, 0, frame) == 0.1f && sd_next_dash_t(0.1f, 0xA, SD_DASH, SD_DASH, 0, frame) == 0.1f);   /* the engine's own two exceptions */
    CHECK(sd_next_dash_t(0.1f, 5, SD_RUN, SD_DASH, 0, frame) == 0.1f);
    CHECK(sd_next_dash_t(0.1f, 8, SD_DASH, SD_DASH, 0, NAN) == 0.1f && sd_next_dash_t(0.1f, 8, SD_DASH, SD_DASH, 0, -1.0f) == 0.1f);
}

int main(void)
{
    test_receiver();
    test_direction();
    test_wire();
    test_dash();
    test_dash_time();
    printf("test_stride: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
