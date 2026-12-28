/* stride_logic.h: which stride the partner's puppet plays while its owner walks (stride.inc), tested offline by tests/test_stride.c.
 *
 * The engine's body controller (state machine 0x725210) asks 0x727540 which stride to play. For a remote player (+0x7920 == 2) that function ignores the input word and the
 * blend and returns one byte of the network record of the player, [sPlayer + 0x1810 + 0x110 * (+0x790C)] + 0x66. Only the Raid netcode fills it (0xB3F54F), so in the
 * campaign it stays 0 = stand still and the puppet slid in its idle pose (playtest 2026-12-28: 76 of 76 samples). */
#ifndef STRIDE_LOGIC_H
#define STRIDE_LOGIC_H
#include <stdint.h>

enum { SD_IDLE = 0, SD_WALK = 7, SD_RUN = 8, SD_HURT = 9, SD_AIM_STILL = 0xF, SD_AIM_MOVE = 0x10 };
#define SD_IS_STEP(v) ((v) >= SD_WALK && (v) <= SD_HURT)

/* the sender: the stride class its own controller plays (player +0x7A3C); 0 = nothing the puppet can replay */
static inline uint8_t sd_wire(uint32_t cls) { return SD_IS_STEP(cls) ? (uint8_t)cls : 0; }

/* the receiver: the next value of the record byte. cur = the byte now, net = the owner's stride (0 also from an older build), blend = pa_loco_blend, blocked = the puppet is
 * scripted here, plays its owner's motions, or no fresh state came. The aim values belong to the engine (its tick 0xB3EFBB derives them from the aim bit). */
static inline uint8_t sd_next(uint8_t cur, uint32_t action, uint8_t net, float blend, int blocked)
{
#ifdef SD_MODEL_BEFORE
    (void)action, (void)net, (void)blend, (void)blocked;
    return cur;
#else
    if (!blocked && (action == 3u || action == 4u)) {
        if (SD_IS_STEP(net)) return net;
        if (blend > 0.0f) return blend >= 0.5f ? SD_RUN : SD_WALK;
    }
    if (SD_IS_STEP(cur)) return SD_IDLE;
    return cur == SD_AIM_MOVE ? SD_AIM_STILL : cur;   /* the engine turns our step into the aimed walk while the aim bit is set and never takes it back by itself */
#endif
}
#endif
