/* How long an enemy replica glides to the position of a record (world.inc, tests/test_wrec_glide.c): pure. The unit is the engine's, 1/60 s at any frame rate (sMain+0x68).
 * The host sends every 66 ms = 4 units. A batch that comes later than that finds the replica already standing: it walks in jerks. So the glide is as much longer as the
 * batches of the last seconds were late, and on an even connection it stays 4. */
#ifndef WREC_GLIDE_H
#define WREC_GLIDE_H

#define WG_UNITS 4
#define WG_UNITS_MAX 7
#define WG_EVERY_MS 67.0f
#define WG_SAME_MS 20u      /* the batches of one tick (many enemies) come together */
#define WG_LOST_MS 125u     /* a gap this long is a lost batch or a pause, not a late one */

typedef struct { unsigned last; int have; float late; } wg_t;

static inline void wg_batch(wg_t *g, unsigned now)
{
    unsigned gap = now - g->last;
    if (g->have && gap < WG_SAME_MS) return;
    if (g->have && gap < WG_LOST_MS) {
        float over = (float)gap - WG_EVERY_MS;
        if (over < 0) over = 0;
        g->late = over > g->late ? over : g->late + (over - g->late) * 0.03f;
    }
    g->have = 1, g->last = now;
}

static inline int wg_units(const wg_t *g)
{
#ifdef WG_MODEL_BEFORE
    (void)g;
    return WG_UNITS;
#else
    int n = WG_UNITS + (int)(g->late * 0.06f + 0.7f);   /* 5 ms and more count as one unit */
    return n > WG_UNITS_MAX ? WG_UNITS_MAX : n;
#endif
}
#endif
