/* glide_logic.h: how the shown position of a remote player moves between and past its 20 Hz samples (coop_session.c rs_push / cs_remote_sample), tested by tests/test_glide.c and
 * tests/test_session.c. Pure.
 *
 * Playtest of 0.4.x: the partner's character jumped back and forth. The samples were shown a fixed 100 ms late; a sample that needed longer (two lost or late packets) left nothing to
 * interpolate, the position ran on in a straight line for up to 250 ms on all three axes, and the next sample snapped it back. At a stop, at the edge of a floor and on a ladder (where
 * the owner stands still between two steps) the straight line is wrong every time. Three changes:
 *   1. the delay follows the link: every sample tells how long its predecessor had to last (gl_need_ms); the delay goes up to that within a second and comes back slowly;
 *   2. the run past the newest sample brakes (gl_ahead_ms), never moves the height, and does not happen at all in a move whose path is not a straight line (gl_straight);
 *   3. what is left of the error when a sample arrives is worked off over GL_ERR_TAU_MS instead of in one frame (gl_err_*). A teleport is never smoothed.
 * -DGL_MODEL_BEFORE = the behaviour before (tests/build.sh: test_glide must fail with it). */
#ifndef GLIDE_LOGIC_H
#define GLIDE_LOGIC_H
#include <math.h>
#include <stdint.h>

#define GL_AHEAD_MAX_MS 250
#define GL_DELAY_MAX_MS 220.0f    /* the partner is never shown later than this because of jitter */
#define GL_DELAY_UP_MS 5.0f       /* per accepted sample (50 ms): the shown time runs at most 10 % slower while the delay grows */
#define GL_DELAY_DOWN_MS 0.25f    /* and 0.5 % faster while it shrinks */
#define GL_NEED_MARGIN_MS 5.0f
#define GL_NEED_IGNORE_MS 500.0f  /* a gap this long is a stall (loading, Alt-Tab), not jitter */
#define GL_ERR_TAU_MS 80.0f
#define GL_ERR_MAX 150.0f         /* units: a larger correction is a real jump, shown at once */

/* fence, jump over, climb, drop, fall, ladder, step up (55..83), long jump (85): the owner's body follows a motion, not the stick. 84 (slam_on_brake) stays on the floor */
static inline int gl_is_traversal(uint32_t a) { return (a >= 55u && a <= 83u) || a == 85u; }

/* the moves whose body follows a motion through a place where a standing body does not fit: the ones above and the walk sideways through a narrow gap (100..107). The puppet is held in
 * the waiting action there, whose collision kept it on the upper floor when its owner stepped down inside the gap (playtest 2026-12-29: 50 units above him) */
static inline int gl_rides_motion(uint32_t a)
{
#ifndef GL_MODEL_BEFORE_GAP
    if (a >= 100u && a <= 107u) return 1;
#endif
    return gl_is_traversal(a);
}

/* may the position run on past the newest sample? Only from one sample of a plain move to the next of the same */
static inline int gl_straight(uint32_t act_prev, uint32_t act_new)
{
#ifdef GL_MODEL_BEFORE
    (void)act_prev, (void)act_new;
    return 1;
#else
    if (gl_is_traversal(act_prev) || gl_is_traversal(act_new)) return 0;
    return act_new != 0x80000000u && act_new > 2u;   /* a scripted event, waiting (0, 1) and coming to a stop (2) end where the last sample is */
#endif
}

/* the milliseconds of travel shown `ahead` ms past the newest sample: full speed at first, standing still at GL_AHEAD_MAX_MS (half the distance of the straight line) */
static inline float gl_ahead_ms(int ahead)
{
    float d = ahead < 0 ? 0.0f : ahead > GL_AHEAD_MAX_MS ? (float)GL_AHEAD_MAX_MS : (float)ahead;
#ifdef GL_MODEL_BEFORE
    return d;
#else
    return d - d * d / (2.0f * (float)GL_AHEAD_MAX_MS);
#endif
}
static inline int gl_axis_runs_on(int axis)
{
#ifdef GL_MODEL_BEFORE
    (void)axis;
    return 1;
#else
    return axis != 1;   /* the height: a fall, a stair or a slope ends without a warning */
#endif
}

/* a new sample: `need` = the age (sender clock, at the best delivery time) the previous newest sample had reached when this one arrived. A delay below it had nothing to interpolate */
typedef struct { float want, cur; } gl_delay_t;   /* want: the recent maximum of the need, cur: the delay in use, ms (0 = not started: the base) */
static inline void gl_delay_sample(gl_delay_t *g, float base, float need)
{
    if (!(g->cur >= base)) g->cur = base;
#ifndef GL_MODEL_BEFORE
    float top = base > GL_DELAY_MAX_MS ? base : GL_DELAY_MAX_MS;
    if (need >= 0.0f && need < GL_NEED_IGNORE_MS && need + GL_NEED_MARGIN_MS > g->want) g->want = need + GL_NEED_MARGIN_MS;
    else g->want -= GL_DELAY_DOWN_MS;
    if (g->want < base) g->want = base;
    if (g->want > top) g->want = top;
    if (g->cur < g->want) g->cur = g->cur + GL_DELAY_UP_MS < g->want ? g->cur + GL_DELAY_UP_MS : g->want;
    else if (g->cur > g->want) g->cur = g->cur - GL_DELAY_DOWN_MS > g->want ? g->cur - GL_DELAY_DOWN_MS : g->want;
#else
    (void)need;
#endif
}
static inline float gl_delay_ms(const gl_delay_t *g, float base) { return g->cur > base ? g->cur : base; }

/* the clock offset of the best delivery: the minimum of the last 10 to 20 s, not of the whole session. A route that got slower for good (relay change, a full router queue) left every sample
 * too late for GL_DELAY_MAX_MS, and the partner frozen, for as long as the old minimum took to creep up (0.1 ms a second) */
#define GL_OFF_WINDOW_MS 10000u
typedef struct { uint32_t t0, last; double cur, prev, rel; int on; } gl_off_t;
static inline double gl_off_push(gl_off_t *w, double d, uint32_t now)
{
    if (!w->on) return w->on = 1, w->t0 = w->last = now, w->cur = w->prev = w->rel = d;
#ifdef GL_MODEL_BEFORE_WINDOW
    w->rel += (double)(int32_t)(now - w->last) * 0.0001;
    if (d < w->rel) w->rel = d;
#else
    if (now - w->t0 >= GL_OFF_WINDOW_MS) w->prev = w->cur, w->cur = d, w->t0 = now;
    else if (d < w->cur) w->cur = d;
    double best = w->cur < w->prev ? w->cur : w->prev;
    w->rel = best > w->rel + (double)GL_DELAY_UP_MS ? w->rel + (double)GL_DELAY_UP_MS : best;   /* up in small steps: the shown time never runs backwards */
#endif
    w->last = now;
    return w->rel;
}

/* what is left of a correction `dt` ms after the sample that made it */
static inline float gl_err_left(int32_t dt)
{
#ifdef GL_MODEL_BEFORE
    (void)dt;
    return 0.0f;
#else
    if (dt < 0) dt = 0;
    if (dt > 10 * (int32_t)GL_ERR_TAU_MS) return 0.0f;
    return expf(-(float)dt / GL_ERR_TAU_MS);
#endif
}
/* the correction of a new sample: shown = the position on the screen just before it, now = the position the samples give with it. 0 = none (a jump) */
static inline int gl_err_make(float err[3], const float shown[3], const float now[3], int jump)
{
    float d2 = 0.0f;
    for (int i = 0; i < 3; i++) err[i] = shown[i] - now[i], d2 += err[i] * err[i];
    if (!jump && d2 <= GL_ERR_MAX * GL_ERR_MAX) return 1;   /* a NaN fails this too */
    err[0] = err[1] = err[2] = 0.0f;
    return 0;
}
#endif
