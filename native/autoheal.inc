/* autoheal.inc: Moira's and Natalia's health coming back by itself can be switched off ("Rev2 Unified.ini": support_healing=false; in a session the host's choice).
 * FUN_006E3A80 (the vitality object, player +0x6F74) adds health on a timer whenever FUN_006E3660 allows it. Herbs, rescues and Claire's / Barry's own trickle stay as they are. */
#include "features_logic.h"
#define AH_LOG "healing: "
#define AH_SITE 0x6E3A86u
#define AH_ALLOWED_FN 0x6E3660u

static int ah_on(void)
{
    cp_session ss;
    memset(&ss, 0, sizeof ss);
    int on = mg_online();
    if (on) cs_session_get(g_cs, &ss);
    return ft_heal(on, ss.flags, menu_support_healing());
}

static __attribute__((thiscall)) unsigned ah_hook(unsigned vitality)
{
    unsigned a[1] = {vitality}, stock = do_call(2, AH_ALLOWED_FN, a, 1);
    if (!(stock & 0xFF) || ah_on()) return stock;
    unsigned p = rd32(vitality + 0x1CC), raid[2] = {rd32(0x157AE00), 0xFFFFFFFFu};
    if (!p || !ng_armed_char(mg_char(p)) || (do_call(2, 0x887910, raid, 2) & 0xFF)) return stock;
    return 0;
}

static void ah_install(void)   /* from the world hooks and, without a session, from mg_frame */
{
    static int tried;
    if (tried++) return;
    if (!mg_patch_call(AH_SITE, AH_ALLOWED_FN, (void *)ah_hook)) r2_log(AH_LOG "the bytes at %08x are not the expected ones: support_healing has no effect", AH_SITE);
    else r2_log(AH_LOG "the support characters heal by themselves: %s", ah_on() ? "yes, as in the game" : "NO (support_healing=false)");
}
