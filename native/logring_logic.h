/* The log lines that wait in memory for the disk: a pure ring of bytes (tests/test_logring.c). A line goes in whole or not at all, so a full ring never cuts one and never makes the game wait. */
#ifndef LOGRING_LOGIC_H
#define LOGRING_LOGIC_H
#include <string.h>

#define LR_CAP (512u * 1024u)   /* a power of two; the busiest second of the playtests was about 15 KB */

typedef struct {
    char mem[LR_CAP];
    unsigned in, out;   /* running counts: in - out = bytes waiting */
    unsigned lost;      /* lines that found the ring full since the last lr_lost */
} lr_ring;

static inline unsigned lr_waiting(const lr_ring *r) { return r->in - r->out; }
static inline int lr_half(const lr_ring *r) { return lr_waiting(r) > LR_CAP / 2; }

static inline int lr_put(lr_ring *r, const char *text, unsigned len)
{
    if (len > LR_CAP - lr_waiting(r)) {
        r->lost++;
        return 0;
    }
    unsigned at = r->in % LR_CAP, first = len < LR_CAP - at ? len : LR_CAP - at;
    memcpy(r->mem + at, text, first), memcpy(r->mem, text + first, len - first);
    r->in += len;
    return 1;
}

static inline unsigned lr_take(lr_ring *r, char *out, unsigned max)
{
    unsigned n = lr_waiting(r) < max ? lr_waiting(r) : max, at = r->out % LR_CAP, first = n < LR_CAP - at ? n : LR_CAP - at;
    memcpy(out, r->mem + at, first), memcpy(out + first, r->mem, n - first);
    r->out += n;
    return n;
}

static inline unsigned lr_lost(lr_ring *r)
{
    unsigned n = r->lost;
    r->lost = 0;
    return n;
}
#endif
