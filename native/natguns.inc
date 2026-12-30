/* natguns.inc: what Natalia needs besides moiraguns.inc to carry guns next to Barry (natguns_logic.h). Included from moiraguns.inc. */
#define NG_LOG "natguns: "
#define NG_BONUS_FN 0x9766A0u          /* thiscall (bonus record, bit): is that bonus unlocked? */
#define NG_BONUS_DROP 0x713EA5u        /* FUN_00713BD0: false takes 0x102 out of the inventory */
#define NG_BONUS_RESTORE 0x6F6787u     /* FUN_006F65C0: false leaves 0x102 out when the inventory is restored */
#define NG_KEY2_SITE 0x70CF8Cu         /* FUN_0070CE80, the second weapon key: "is this Natalia?" */
#define NG_BANKS 0x7A90u               /* 16 resource pointers {vtable, object}: 2 the motions with a one-handed gun, 3 with a two-handed one */

static int g_ng_on;   /* the pistol is safe: without the patches she gets no gun at all */

static __attribute__((thiscall)) unsigned ng_bonus_hook(unsigned rec, unsigned bit)
{
    unsigned a[2] = {rec, bit};
    int stock = (do_call(2, NG_BONUS_FN, a, 2) & 0xFF) != 0;
    return (unsigned)ng_bonus(stock, bit, mg_guns_on());
}

static unsigned __cdecl ng_key2_hook(unsigned p)
{
    unsigned chr = mg_char(p);
    if (chr != NG_CHAR_NATALIA || !mg_guns_on()) return chr;
    unsigned item = item_id_at((int)(rd32(p + 0x790C) & 0xFF), MG_GUN_FIRST + 1), brick = rd32(p + 0x7360), a[1] = {brick};
    int has_brick = brick && (do_call(2, 0x678320, a, 1) & 0xFF);
    int out = item && equipped_item(p, 1) == item && mg_hand(p) == 1;
    return ng_key2_gun(mg_category(item) != 0, out, has_brick) ? MG_CHAR_MOIRA : chr;
}

static void ng_install(void)
{
    g_ng_on = mg_patch_call(NG_BONUS_DROP, NG_BONUS_FN, (void *)ng_bonus_hook) && mg_patch_call(NG_BONUS_RESTORE, NG_BONUS_FN, (void *)ng_bonus_hook);
    int key2 = mg_patch_call(NG_KEY2_SITE, 0x403380, (void *)ng_key2_hook);
    r2_log(NG_LOG "%s, second weapon key %s", g_ng_on ? "on: her pistol stays with her" : "the bytes of the bonus checks are not the expected ones: Natalia stays unarmed", key2 ? "on" : "off");
}

/* both PCs: she gets the common gun motions her partner has loaded (the same resource, one more reference) */
static void ng_banks(unsigned p, unsigned q)
{
    static int logs;
    if (mg_char(p) != NG_CHAR_NATALIA) return;
    unsigned gun = equipped_item(p, 1);
    for (unsigned k = 2; k <= 3; k++) {
        unsigned at = NG_BANKS + 8 * k, res = rd32(q + at + 4), a[1] = {res};
        if (!ng_bank_due(gun, rd32(p + at), rd32(q + at), rd32(p + at + 4), res)) continue;
        do_call(2, 0xC0DCE0, a, 1);
        wr(p + at + 4, &res, 4);
        if (logs++ < 20) r2_log(NG_LOG "%s-handed gun motions taken from her partner's (%08x)", k == 2 ? "one" : "two", res);
    }
}

/* the gun away and the hand free again: Natalia has no lantern to put into slot 1 */
static int ng_put_away(unsigned p)
{
    unsigned none = 0;
    g_mg_did = 1;
    story_equip(p, -1, 0, 1);
    wr(p + 0x73A0, &none, 4);
    return !mg_category(equipped_item(p, 1));
}
