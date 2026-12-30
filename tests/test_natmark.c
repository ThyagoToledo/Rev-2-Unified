/* Natalia's point on the other PC (native/natmark_logic.h). */
#include <stdio.h>
#include "../native/natmark_logic.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

/* the host holds the point for `hold` ms, looked at every 66 ms: how long is the client's marker dark while the host's is lit? */
static int dark_ms(unsigned hold, uint32_t t0, int *msgs)
{
    nm_track t;
    memset(&t, 0, sizeof t);
    int dark = 0;
    uint32_t until = 0;
    *msgs = 0;
    for (unsigned ms = 0; ms < hold + 4000; ms += 66) {
        float left = ms <= hold ? 3.0f : 3.0f - (float)(ms - hold) / 1000.0f;
        if (nm_due(&t, 0x1000, left, t0 + ms)) (*msgs)++, until = ms + NM_SHOW_MS;
        if (left > 0.0f && ms >= until) dark += 66;
    }
    return dark;
}

int main(void)
{
    int n;
    CHECK(dark_ms(0, 1000, &n) <= 66 && n == 1);
    CHECK(dark_ms(5000, 1000, &n) <= NM_SLACK_MS + 66 && n >= 8 && n <= 12);
    CHECK(dark_ms(5000, 0xFFFFF000u, &n) <= NM_SLACK_MS + 66 && n >= 8 && n <= 12);   /* the tick count wraps */

    nm_track t;
    memset(&t, 0, sizeof t);
    CHECK(!nm_due(&t, 0x1000, 0.0f, 10) && !nm_due(&t, 0x1000, -1.0f, 10) && !nm_due(&t, 0, 3.0f, 10));
    CHECK(!nm_due(&t, 0x1000, 0.0f / 0.0f, 10) && !nm_due(&t, 0x1000, 1e9f, 10));
    CHECK(nm_due(&t, 0x1000, 3.0f, 10) && nm_due(&t, 0x2000, 3.0f, 10));      /* each weak point on its own */
    CHECK(!nm_due(&t, 0x1000, 3.0f, 76) && !nm_due(&t, 0x2000, 2.9f, 110));
    CHECK(nm_due(&t, 0x1000, 3.0f, 5000));                                    /* pointed at again */
    for (unsigned i = 0; i < 100; i++) CHECK(nm_due(&t, 0x3000 + i, 3.0f, 6000 + i));   /* more than the table holds */
    CHECK(!nm_due(&t, 0x3000 + 99, 3.0f, 6200));

    CHECK(nm_kind(0x586B40) == NM_REVENANT && nm_kind(0x586DE0) == NM_BOSS && nm_kind(0x5DF5D0) == NM_NONE && nm_kind(0) == NM_NONE);
    CHECK(nm_flag_ofs(NM_REVENANT) == 0xB3A4 && nm_flag_bit(NM_REVENANT) == 8 && nm_time_ofs(NM_REVENANT) == 0xB39C);
    CHECK(nm_flag_ofs(NM_BOSS) == 0xB3CC && nm_flag_bit(NM_BOSS) == 1 && nm_time_ofs(NM_BOSS) == 0xB3C8);
    CHECK(nm_place(0) == 0x7328 && nm_place(9) == 0x734C && nm_place(10) == 0xB464 && nm_place(14) == 0xB474 && nm_place(15) == 0xB5A0);

    uint8_t m[NM_MSG_LEN];
    int32_t a;
    uint16_t b, c, k;
    nm_pack(m, -7, 65535, 12, 0x8001);
    CHECK(nm_unpack(m, NM_MSG_LEN, &a, &b, &c, &k) && a == -7 && b == 65535 && c == 12 && k == 0x8001);
    CHECK(!nm_unpack(m, NM_MSG_LEN - 1, &a, &b, &c, &k));
    nm_pack(m, 1, 2, 3, 0);
    CHECK(!nm_unpack(m, NM_MSG_LEN, &a, &b, &c, &k));

    printf("test_natmark: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
