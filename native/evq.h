/* The world events between the session and the game thread (coop_game.inc, tests/test_evq.c): pure. One poll takes everything that arrived while the game was away
 * (Alt-Tab, a lost display, a long hitch) before the first event is handled, and these are deaths, doors and items: with 32 places the oldest were lost without a word. */
#ifndef EVQ_H
#define EVQ_H
#include <string.h>
#include "coop_proto.h"

#ifndef EVQ_MODEL_BEFORE
#define EVQ_CAP 1024u   /* a power of two: the counters wrap */
#else
#define EVQ_CAP 32u
#endif

typedef struct { cp_event q[EVQ_CAP]; unsigned w, r, lost, most; } evq_t;

static inline void evq_put(evq_t *e, const cp_event *ev)
{
    e->q[e->w++ % EVQ_CAP] = *ev;
    if (e->w - e->r > EVQ_CAP) e->r = e->w - EVQ_CAP, e->lost++;
    if (e->w - e->r > e->most) e->most = e->w - e->r;
}
static inline int evq_get(evq_t *e, cp_event *ev)
{
    if (e->r == e->w) return 0;
    *ev = e->q[e->r++ % EVQ_CAP];
    return 1;
}
#endif
