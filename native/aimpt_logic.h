/* aimpt_logic.h: the partner's lantern light between two samples. Pure (tests/test_aimpt.c); used by pitch.inc.
 * The point is 300000 units away and a new one comes about every 45 ms (STATE): given as it comes the light moves in steps (playtest 2026-12-29 20:55, "late and not smooth"). Here it is a
 * direction from the partner's character that goes to the newest sample at an even speed over a little more than one interval, with a short filter over it that rounds the corners. */
#ifndef AIMPT_LOGIC_H
#define AIMPT_LOGIC_H
#include <math.h>
#include <string.h>

#define AP_STEP_S 0.055f    /* from one sample to the next: STATE_INTERVAL_MS 45 and one frame */
#define AP_TAU_S 0.018f
#define AP_GAP_S 0.25f      /* not asked for this long (level, stale samples): start again on the target */

typedef struct {
    int have;
    float raw[3];           /* the last sample's point */
    float from[3], to[3], cur[3], len, t;
} ap_t;

static inline int ap_norm(float *v, float *len)
{
    float n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(n > 1e-3f) || !(n < 1e9f)) return 0;
    for (int i = 0; i < 3; i++) v[i] /= n;
    if (len) *len = n;
    return 1;
}
/* a step of u from a to b; opposite directions have no way between them: b */
static inline void ap_mix(float *o, const float *a, const float *b, float u)
{
    float r[3];
    for (int i = 0; i < 3; i++) r[i] = a[i] + (b[i] - a[i]) * u;
    if (a[0] * b[0] + a[1] * b[1] + a[2] * b[2] < -0.9f || !ap_norm(r, NULL)) memcpy(r, b, sizeof r);
    memcpy(o, r, sizeof r);
}

/* one frame: `origin` the character, `pt` the newest sample's point, dt seconds since the last call; out = the point to light. 0 = nothing sensible, out untouched */
static inline int ap_step(ap_t *a, const float *origin, const float *pt, float dt, float *out)
{
#ifdef AP_MODEL_BEFORE_SMOOTH
    (void)a, (void)origin, (void)dt;
    memcpy(out, pt, 12);
    return 1;
#else
    float d[3], len;
    for (int i = 0; i < 3; i++) d[i] = pt[i] - origin[i];
    if (!ap_norm(d, &len)) return a->have = 0;
    if (!a->have || !(dt >= 0.0f && dt < AP_GAP_S)) {
        memcpy(a->from, d, 12), memcpy(a->to, d, 12), memcpy(a->cur, d, 12);
        a->t = AP_STEP_S, a->have = 1;
    } else {
        a->t += dt;
        if (memcmp(a->raw, pt, 12)) {   /* a new sample: on from where the line is now */
            float u = a->t / AP_STEP_S, now[3];
            ap_mix(now, a->from, a->to, u > 1.0f ? 1.0f : u);
            memcpy(a->from, now, 12), memcpy(a->to, d, 12);
            a->t = dt;
        }
        float u = a->t / AP_STEP_S, line[3];
        ap_mix(line, a->from, a->to, u > 1.0f ? 1.0f : u);
        ap_mix(a->cur, a->cur, line, 1.0f - expf(-dt / AP_TAU_S));
    }
    memcpy(a->raw, pt, 12);
    a->len = len;
    for (int i = 0; i < 3; i++) out[i] = origin[i] + a->cur[i] * a->len;
    return 1;
#endif
}
#endif
