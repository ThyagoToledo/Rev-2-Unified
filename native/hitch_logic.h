/* Where a long frame goes: pure sums (tests/test_hitch.c); d3d.c feeds one sample per Present and logs the lines. */
#ifndef HITCH_LOGIC_H
#define HITCH_LOGIC_H
#include <stdint.h>

#define HT_LONG_US 200000u   /* one frame this long is named by itself */
#define HT_SLOW_FPS 40u      /* a whole second below this is named too */

typedef struct { uint32_t pass, log, overlay, present, lines; } ht_cost;   /* microseconds inside the frame: the mod's pass, its log writes, its drawing + screenshots, the game's Present */
typedef struct { uint64_t last, second; uint32_t frames, worst; int was_slow; } ht_state;
enum { HT_NONE = 0, HT_LONG = 1, HT_SLOW = 2, HT_FAST = 4 };

/* now = microseconds. HT_LONG: *frame_us is this frame; HT_SLOW: a slow second began or goes on (*fps); HT_FAST: the first normal second after it */
static inline int ht_frame(ht_state *s, uint64_t now, uint32_t *frame_us, uint32_t *fps)
{
    int r = HT_NONE;
    *frame_us = 0, *fps = 0;
    if (!s->last) {
        s->last = s->second = now;
        return r;
    }
    uint64_t dt = now - s->last;
    *frame_us = dt > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)dt;
    s->last = now, s->frames++;
    if (*frame_us > s->worst) s->worst = *frame_us;
    if (*frame_us >= HT_LONG_US) r |= HT_LONG;
    if (now - s->second >= 1000000u) {
        *fps = (uint32_t)((uint64_t)s->frames * 1000000u / (now - s->second));
        int slow = *fps < HT_SLOW_FPS;
        if (slow) r |= HT_SLOW;
        else if (s->was_slow) r |= HT_FAST;
        s->was_slow = slow, s->second = now, s->frames = 0, s->worst = 0;
    }
    return r;
}
#endif
