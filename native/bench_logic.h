/* bench_logic.h: pure rules of the weapon bench (uSmRemodelTable) for Moira and Natalia; replayed by tests/test_bench.c. */
#ifndef BENCH_LOGIC_H
#define BENCH_LOGIC_H
#include "natguns_logic.h"

/* 0x102 is on the bench screen's own list of weapons without upgrades (0x1396778) */
static inline int bn_upgradable(uint32_t item) { return mg_category(item) != MG_CAT_NONE && item != NG_PISTOL; }

/* The game turns 0x17 and 0x18 away from the bench by their character id. With the support guns on and a gun to upgrade she is let in. */
static inline int bn_let_in(unsigned chr, int guns_on, int has_upgradable)
{
#ifdef BN_MODEL_BEFORE_USE
    (void)chr, (void)guns_on, (void)has_upgradable;
    return 0;
#else
    return ng_armed_char(chr) && guns_on && has_upgradable;
#endif
}

/* The bench stops the world of the PC it is used on, and with it what that PC simulates for the partner: never while a session runs. */
static inline int bn_may_pause(int session)
{
#ifdef BN_MODEL_BEFORE_PAUSE
    (void)session;
    return 1;
#else
    return !session;
#endif
}

#endif
