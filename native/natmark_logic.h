/* natmark_logic.h: Natalia points at an enemy and its weak point lights up on both PCs. The pure part, tested by tests/test_natmark.c.
 *
 * Static analysis: the point is a blow with DI+0x2C bit 30. With a second human (gm+0x8F0 = 1) the update of uEm0100 / uEm0200 / uEm0300 reads that bit from the last blow (+0x38E0) and asks
 * the weak point object to show its marker (+0xB3A4 bit 3; uEm3400: +0xB3CC bit 0). The object's update (vtable +0x15C) takes the request and shows the marker for 3 s (+0xB39C; uEm3400:
 * +0xB3C8). The blow is only handled on the host (a client's own blow goes there too, MHIT), so the client's copy never got the request.
 * The host reads the time left and the client's copy gets the same request.
 *
 * -DNM_MODEL_BEFORE = the behaviour of 0.4.2 (nothing is sent). */
#ifndef NATMARK_LOGIC_H
#define NATMARK_LOGIC_H
#include <stdint.h>
#include <string.h>

#define NM_SHOW_MS 3000        /* the marker's time in the game */
#define NM_SLACK_MS 500        /* a held point renews the marker every frame: one message per this time is enough */
#define NM_TRACK 32
#define NM_MSG_LEN 10

enum { NM_NONE = 0, NM_REVENANT, NM_BOSS };
#define NM_UPD_REVENANT 0x586B40u   /* vtable +0x15C of uEm0100WeakPoint, uEm0100WeakNeck, uEm0200WeakPoint, uEm0300WeakPoint */
#define NM_UPD_BOSS 0x586DE0u       /* ... of uEm3400WeakPoint */

static inline int nm_kind(uint32_t update_fn)
{
    return update_fn == NM_UPD_REVENANT ? NM_REVENANT : update_fn == NM_UPD_BOSS ? NM_BOSS : NM_NONE;
}
static inline uint32_t nm_time_ofs(int kind) { return kind == NM_BOSS ? 0xB3C8u : 0xB39Cu; }
static inline uint32_t nm_flag_ofs(int kind) { return kind == NM_BOSS ? 0xB3CCu : 0xB3A4u; }
static inline uint32_t nm_flag_bit(int kind) { return kind == NM_BOSS ? 1u : 8u; }

typedef struct { uint32_t obj, sent; } nm_seen;
typedef struct { nm_seen e[NM_TRACK]; } nm_track;

/* the marker of this weak point has `left_s` seconds to go here: does the other PC have to hear about it? */
static inline int nm_due(nm_track *t, uint32_t obj, float left_s, uint32_t now)
{
#ifdef NM_MODEL_BEFORE
    (void)t, (void)obj, (void)left_s, (void)now;
    return 0;
#endif
    if (!obj || !(left_s > 0.0f) || left_s > 60.0f) return 0;
    int at = -1, old = 0;
    for (int i = 0; i < NM_TRACK; i++) {
        if (t->e[i].obj == obj) at = i;
        if (!t->e[i].obj) old = i;
        else if (t->e[old].obj && now - t->e[i].sent > now - t->e[old].sent) old = i;
    }
    if (at >= 0) {
        uint32_t age = now - t->e[at].sent;
        int there = age < NM_SHOW_MS ? (int)(NM_SHOW_MS - age) : 0;
        if ((int)(left_s * 1000.0f) <= there + NM_SLACK_MS) return 0;
    } else at = old;
    t->e[at].obj = obj, t->e[at].sent = now;
    return 1;
}

/* layout a (i32), b, c (u16), the weak points of the enemy (one bit per place of nm_place) */
static inline void nm_pack(uint8_t *m, int32_t a, uint16_t b, uint16_t c, uint16_t mask)
{
    memcpy(m, &a, 4), memcpy(m + 4, &b, 2), memcpy(m + 6, &c, 2), memcpy(m + 8, &mask, 2);
}
static inline int nm_unpack(const uint8_t *m, unsigned len, int32_t *a, uint16_t *b, uint16_t *c, uint16_t *mask)
{
    if (len < NM_MSG_LEN) return 0;
    memcpy(a, m, 4), memcpy(b, m + 4, 2), memcpy(c, m + 6, 2), memcpy(mask, m + 8, 2);
    return *mask != 0;
}

/* where an enemy keeps its weak points: 0..9 the body parts, 10..14 the five of uEm0100, 15 the one of uEm0200 / uEm0300 (also part 0) */
#define NM_PLACES 16
static inline uint32_t nm_place(int i) { return i < 10 ? 0x7328u + 4u * (uint32_t)i : i < 15 ? 0xB464u + 4u * (uint32_t)(i - 10) : 0xB5A0u; }

#endif
