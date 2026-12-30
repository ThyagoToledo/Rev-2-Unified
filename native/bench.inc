/* bench.inc: the weapon bench for Moira and Natalia, without freezing the partner (bench_logic.h). Included from moiraguns.inc.
 * The bench stays each human's own screen: its action is still never replayed on the other PC (OS_REMODEL_OP). */
#include "bench_logic.h"
#define BN_LOG "bench: "
#define BN_PAUSE_SITE 0x800533u   /* FUN_00800430 opens the screen: the request to pause the world, answer unused */
#define BN_PAUSE_FN 0xA919A0u

static int bn_has_upgradable(unsigned p)
{
    int inv = (int)(rd32(p + 0x790C) & 0xFF);
    for (unsigned i = 0; i < 4; i++) if (bn_upgradable(item_id_at(inv, MG_GUN_FIRST + i))) return 1;
    return 0;
}

/* FUN_007FFF00 (may this player use the bench?) asks twice for the character and refuses 0x17 and 0x18 */
static unsigned __cdecl bn_char_hook(unsigned p)
{
    unsigned chr = mg_char(p);
    return bn_let_in(chr, mg_guns_on(), bn_has_upgradable(p)) ? MG_CHAR_CLAIRE : chr;
}

static __attribute__((thiscall)) unsigned bn_pause_hook(unsigned main_unit)
{
    static int logs;
    unsigned a[1] = {main_unit};
    if (bn_may_pause(g_state == G_RUN)) return do_call(2, BN_PAUSE_FN, a, 1);
    if (logs++ < 10) r2_log(BN_LOG "opened in a session: the game goes on for both players");
    return 0;
}

static void bn_install(void)
{
    int use = mg_patch_call(0x7FFFD9u, 0x403380, (void *)bn_char_hook) && mg_patch_call(0x7FFFEBu, 0x403380, (void *)bn_char_hook);
    r2_log(BN_LOG "for the support characters: %s", use ? "on" : "off");
}

/* with or without the support guns */
static void bn_install_pause(void)
{
    static int tried;
    if (tried++) return;
    int run = mg_patch_call(BN_PAUSE_SITE, BN_PAUSE_FN, (void *)bn_pause_hook);
    r2_log(BN_LOG "without a pause in a session: %s", run ? "on" : "off");
}
