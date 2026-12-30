#include <stdio.h>
#include <string.h>
#include "../native/hitch_logic.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

int main(void)
{
    ht_state s;
    memset(&s, 0, sizeof s);
    uint32_t us, fps;
    uint64_t t = 5000000;
    int any = ht_frame(&s, t, &us, &fps);
    for (int i = 0; i < 180; i++) any |= ht_frame(&s, t += 16667, &us, &fps);
    CHECK(any == HT_NONE);   /* 3 s of 60 fps say nothing */
    int r = ht_frame(&s, t += 1188000, &us, &fps);
    CHECK((r & HT_LONG) && us == 1188000 && (r & HT_SLOW));
    int fast = 0, slow = 0;
    for (int i = 0; i < 70; i++) r = ht_frame(&s, t += 16667, &us, &fps), fast += !!(r & HT_FAST), slow += !!(r & HT_SLOW);
    CHECK(fast == 1 && slow == 0);
    for (int i = 0; i < 61; i++) r = ht_frame(&s, t += 50000, &us, &fps), slow += !!(r & HT_SLOW), any |= r & HT_LONG;
    CHECK(slow >= 2 && !(any & HT_LONG));   /* 20 fps: slow seconds, no single long frame */
    printf("test_hitch: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
