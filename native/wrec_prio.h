/*
 * wrec_prio.h: O6 (Rev2CoopPlus) enemy state delta-check and distance priority.
 *
 * Pure, testable logic with zero game dependencies. Guarantees every live enemy
 * is refreshed at least once per WREC_PRIO_REFRESH_MS (well below the 10 s
 * orphan timeout WREC_ORPHAN_MS), while skipping redundant updates for distant
 * idle enemies whose position/HP/action/state did not change.
 *
 * Author: ThyagoToledo
 */
#ifndef WREC_PRIO_H
#define WREC_PRIO_H

#include <stdint.h>
#include <math.h>

#define WREC_PRIO_NEAR_SQ (2500.0f * 2500.0f) /* ~25 m combat priority radius */
#define WREC_PRIO_POS_EPS_SQ (4.0f * 4.0f)    /* ignore sub-4-unit float jitter */
#define WREC_PRIO_REFRESH_MS 1000u            /* mandatory keepalive << 10 s orphan limit */
#define WREC_PRIO_SLOTS 128u
#ifndef WREC_MODEL_BEFORE_REPEAT
#define WREC_PRIO_REPEAT 2u
#else
#define WREC_PRIO_REPEAT 0u
#endif

typedef struct {
    int valid;
    int32_t a;
    uint16_t b, c;
    float pos[3];
    int16_t hp;
    uint16_t act;
    uint32_t pstate;
    uint8_t target;
    uint32_t sent_ms;
    uint8_t again;   /* the batches are unreliable: a change goes out this many more times */
} wrec_snap_t;

static inline float wrec_dist2(const float a[3], const float b[3])
{
    float dx = a[0] - b[0];
    float dy = a[1] - b[1];
    float dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz;
}

static inline int wrec_is_near_any(const float epos[3], const float p0[3], int has_p0,
                                   const float p1[3], int has_p1)
{
    if (!has_p0 && !has_p1)
        return 1; /* Fail safe: without player positions, treat all enemies as near */
    if (has_p0 && wrec_dist2(epos, p0) <= WREC_PRIO_NEAR_SQ)
        return 1;
    if (has_p1 && wrec_dist2(epos, p1) <= WREC_PRIO_NEAR_SQ)
        return 1;
    return 0;
}

static inline int wrec_snap_matches_id(const wrec_snap_t *s, int32_t a, uint16_t b, uint16_t c)
{
    return s->valid && s->a == a && s->b == b && s->c == c;
}

static inline int wrec_should_send_delta(const wrec_snap_t *prev,
                                         int32_t a, uint16_t b, uint16_t c,
                                         const float pos[3], int16_t hp, uint16_t act,
                                         uint32_t pstate, uint8_t target,
                                         int near_player, uint32_t now_ms)
{
    if (!prev || !wrec_snap_matches_id(prev, a, b, c))
        return 1; /* First sighting or reused slot */
    if (near_player)
        return 1; /* Keep close combat enemies at full 15 Hz */
    if (prev->hp != hp || prev->act != act || prev->pstate != pstate || prev->target != target)
        return 1; /* Discrete state changed */
    if (wrec_dist2(prev->pos, pos) > WREC_PRIO_POS_EPS_SQ)
        return 1; /* Moved meaningfully */
    if (prev->again)
        return 1; /* A lost batch must not leave the old state on the replica until the keepalive */
    if ((uint32_t)(now_ms - prev->sent_ms) >= WREC_PRIO_REFRESH_MS)
        return 1; /* Periodic keepalive so replica never becomes orphan */
    return 0;
}

static inline void wrec_snap_store(wrec_snap_t *s,
                                   int32_t a, uint16_t b, uint16_t c,
                                   const float pos[3], int16_t hp, uint16_t act,
                                   uint32_t pstate, uint8_t target, uint32_t now_ms)
{
    int same = wrec_snap_matches_id(s, a, b, c) && s->hp == hp && s->act == act && s->pstate == pstate && s->target == target &&
               wrec_dist2(s->pos, pos) <= WREC_PRIO_POS_EPS_SQ;
    s->again = same ? (uint8_t)(s->again ? s->again - 1 : 0) : (uint8_t)WREC_PRIO_REPEAT;
    s->valid = 1;
    s->a = a;
    s->b = b;
    s->c = c;
    s->pos[0] = pos[0];
    s->pos[1] = pos[1];
    s->pos[2] = pos[2];
    s->hp = hp;
    s->act = act;
    s->pstate = pstate;
    s->target = target;
    s->sent_ms = now_ms;
}

#endif /* WREC_PRIO_H */
