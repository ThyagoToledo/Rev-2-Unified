/* test_bench.c: the weapon bench for the support characters (native/bench_logic.h).
 * -DBN_MODEL_BEFORE_USE (the stock refusal) and -DBN_MODEL_BEFORE_PAUSE (the stock pause) must fail. */
#include <stdio.h>
#include <string.h>
#include "../native/bench_logic.h"

static int g_fail, g_ok;
#define CHECK(c) do { if (c) g_ok++; else g_fail++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

int main(void)
{
    CHECK(bn_let_in(MG_CHAR_MOIRA, 1, 1) && bn_let_in(NG_CHAR_NATALIA, 1, 1));
    CHECK(!bn_let_in(MG_CHAR_MOIRA, 0, 1) && !bn_let_in(NG_CHAR_NATALIA, 1, 0));
    CHECK(!bn_let_in(MG_CHAR_CLAIRE, 1, 1) && !bn_let_in(NG_CHAR_BARRY, 1, 1));   /* theirs is the game's own answer */
    CHECK(bn_upgradable(0x105) && bn_upgradable(0x10C));
    CHECK(!bn_upgradable(NG_PISTOL) && !bn_upgradable(0) && !bn_upgradable(MG_LIGHT_ITEM));
    CHECK(!bn_may_pause(1));
    CHECK(bn_may_pause(0));   /* alone: as in the stock game */
    printf("bench: %d ok, %d failed\n", g_ok, g_fail);
    return g_fail != 0;
}
