/* stride_logic.h: which stride the partner's puppet plays while its owner walks (stride.inc), tested offline by tests/test_stride.c.
 *
 * The engine's body controller (state machine 0x725210) asks 0x727540 which stride to play. For a remote player (+0x7920 == 2) that function ignores the input word and the
 * blend and returns one byte of the network record of the player, [sPlayer + 0x1810 + 0x110 * (+0x790C)] + 0x66. Only the Raid netcode fills it (0xB3F54F), so in the
 * campaign it stays 0 = stand still and the puppet slid in its idle pose (playtest 2026-12-28: 76 of 76 samples).
 *
 * Forward, back or sideways: the motion picker 0x6FB9C0 takes the sector of +0x7958 (direction of the movement, degrees in the world) minus the body's yaw. For a local player
 * +0x7958 = +0x7954 + +0x7950; the stock receiver (0xB403E0, Raid) writes all three, the mod wrote +0x7950 only, so the puppet ran forward with whatever side step the stale
 * value gave (playtest 2026-12-28: 106 of 537 samples right). Both parts are in every STATE (aim, elev), from older builds too.
 *
 * In the Raid the sender puts EVERY value of the function on the wire, in every action (0xB3EB70), and the receiver stores it as it comes (0xB3F2C0). The mod passed on only the
 * steps, and only in the actions walk / crouched walk. The rest of the body's controller had nothing to work with (playtest 2026-12-29): the quick turn (class 5 / 6) spun the
 * character with its feet still; while it aims the controller answers ONLY to 0xF (stand) and 0x10 (walk), so the legs froze or changed every frame; in a reload or a shot the byte
 * was 0. -DSD_MODEL_BEFORE_FULL = that. */
#ifndef STRIDE_LOGIC_H
#define STRIDE_LOGIC_H
#include <stdint.h>
#include <math.h>

/* SD_RUN is the trot. The fast run is SD_DASH (its variant SD_SPRINT), and the controller reports it starting as SD_DASH_START, a class it does not take as an input */
enum { SD_IDLE = 0, SD_TURN_L = 2, SD_TURN_R = 3, SD_QUICK_L = 5, SD_QUICK_R = 6, SD_WALK = 7, SD_RUN = 8, SD_HURT = 9, SD_DASH_START = 0xA, SD_DASH = 0xB, SD_SPRINT = 0xD, SD_AIM_STILL = 0xF, SD_AIM_MOVE = 0x10 };
#ifndef SD_MODEL_BEFORE_DASH
#define SD_IS_STEP(v) (((v) >= SD_WALK && (v) <= SD_HURT) || (v) == SD_DASH || (v) == SD_SPRINT)
#else
#define SD_IS_STEP(v) ((v) >= SD_WALK && (v) <= SD_HURT)
#endif

/* turning on the spot (2 / 3) and the quick turn by 180 degrees (5 / 6). A value that stays does not start the turn again: the turn's own states only read it to know whether to leave */
#define SD_IS_TURN(v) ((v) == SD_TURN_L || (v) == SD_TURN_R || (v) == SD_QUICK_L || (v) == SD_QUICK_R)
#define SD_CTRL_AIM 4u    /* player +0x78E8 bit 2: aims */
#define SD_CTRL_BODY 8u   /* bit 3: the body controller runs. Without it the class at +0x7A3C is a leftover */

/* the sender: the stride class its own controller plays (player +0x7A3C); 0 = nothing the puppet can replay. The run stop (0xC) goes as 0: the puppet's controller plays its own */
static inline uint8_t sd_wire(uint32_t cls, uint32_t ctrl)
{
#ifndef SD_MODEL_BEFORE_FULL
    if (!(ctrl & SD_CTRL_BODY)) return SD_IDLE;
    if (SD_IS_TURN(cls) || cls == SD_AIM_STILL || cls == SD_AIM_MOVE) return (uint8_t)cls;
#else
    (void)ctrl;
#endif
#ifndef SD_MODEL_BEFORE_DASH
    if (cls == SD_DASH_START) return SD_DASH;
#endif
    return SD_IS_STEP(cls) ? (uint8_t)cls : 0;
}

/* the receiver: the next value of the record byte. cur = the byte now, net = the owner's stride (0 also from an older build), blend = pa_loco_blend, blocked = the puppet is
 * scripted here, plays its owner's motions, or no fresh state came. aiming = the PUPPET's aim bit: it comes from its own action, a moment before or after its owner's sample, and
 * decides which values its controller understands. An older partner sends 0 while it aims: the blend (the stick) tells the aimed walk from standing. */
static inline uint8_t sd_next(uint8_t cur, uint32_t action, uint8_t net, float blend, int blocked, int aiming)
{
#ifdef SD_MODEL_BEFORE
    (void)action, (void)net, (void)blend, (void)blocked, (void)aiming;
    return cur;
#else
#ifndef SD_MODEL_BEFORE_FULL
    if (!blocked) {
        int step = SD_IS_STEP(net) || net == SD_AIM_MOVE;
        if (aiming) return step || (net == SD_IDLE && blend > 0.0f) ? SD_AIM_MOVE : SD_AIM_STILL;
        if (net == SD_AIM_MOVE) return SD_WALK;
        if (step || SD_IS_TURN(net)) return net;
    }
    if (SD_IS_TURN(cur)) cur = SD_IDLE;
#else
    (void)aiming;
#endif
    if (!blocked && (action == 3u || action == 4u)) {
        if (SD_IS_STEP(net)) return net;
        if (blend > 0.0f) return blend >= 0.5f ? SD_RUN : SD_WALK;
    }
    if (SD_IS_STEP(cur)) return SD_IDLE;
    return cur == SD_AIM_MOVE ? SD_AIM_STILL : cur;   /* the engine turns our step into the aimed walk while the aim bit is set and never takes it back by itself */
#endif
}

/* the receiver: the next +0x7A48, the seconds the character has been dashing. The controller leaves the dash start (state 8, a short motion) for the continuous run (state 9) only
 * when this timer passes [sPlayer + 0x104] (0x727062), and plays the run stop only past [sPlayer + 0x108] (0x7270C2). The engine adds the frame time to it (0x7245C4) while the
 * stride is a dash, the state is neither 0 nor 0xA, and bit 0 of the command word +0x78F8 (the stick is moved) is set. Nobody sets that bit on a campaign puppet (the Raid receiver
 * 0xB416F0 does), so the puppet stayed in the dash start for the whole run. The bit is read by many action updates: the timer is fed instead, under the engine's own conditions. */
static inline float sd_next_dash_t(float t, uint32_t state, uint32_t cls, uint8_t net, uint32_t cmd, float frame)
{
#ifdef SD_MODEL_BEFORE_DASHTIME
    (void)state, (void)cls, (void)net, (void)cmd, (void)frame;
    return t;
#else
    if (net != SD_DASH || (cls != SD_DASH_START && cls != SD_DASH) || state == 0u || state == 0xAu) return t;
    if (cmd & 1u) return t;   /* the engine counts by itself */
    if (!(frame > 0.0f && frame < 1000.0f) || !(t >= 0.0f && t < 100000.0f)) return t;
    return t + frame;
#endif
}

/* the receiver: the next +0x7958, in [-180, 180]. The engine wraps angles by adding 360 in a loop: a garbage float from the wire must not get there. */
static inline float sd_next_dir(float cur, float aim, float base)
{
#ifdef SD_MODEL_BEFORE_DIR
    (void)aim, (void)base;
    return cur;
#else
    float d = aim + base;
    if (!(fabsf(d) <= 1080.0f)) return cur;
    return remainderf(d, 360.0f);
#endif
}
#endif
