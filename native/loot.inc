/* Equal loot, game side (rules in loot_logic.h). Included after story.inc (o_putitem, player_obj). */
static int w_loot_equal(void)
{
    cp_session ss;
    memset(&ss, 0, sizeof ss);
    int on = g_cs && cs_active(g_cs);
    if (on) cs_session_get(g_cs, &ss);
    return lt_equal(on, ss.flags, menu_loot_mode());
}

/* the trampoline, not the hook: no PICKUP / GRANT goes back; the INV mirror reports the new entry as usual */
static int w_loot_put(void *ctx, unsigned item, unsigned count)
{
    unsigned char out[16];
    memset(out, 0, sizeof out);
    o_putitem(ctx, out, (int)item, count, 0, 0, 0);
    return out[0] != 0;
}

/* 1 = handled here, 0 = consume this PC's object as in shared loot */
static int w_loot_pickup(unsigned item, unsigned count, int a, unsigned b, unsigned c, unsigned flag, int slot)
{
    int equal = w_loot_equal();
    int act = lt_partner_pickup(equal, !p2g_pickup_consumes_remote(equal, p2g_classify_item(item)), a);
    if (act == LT_CONSUME) return 0;
    if (act == LT_KEEP) {
        lt_keep(&g_lt, a, b, c);
        r2_log(W_LOG "PICKUP kept local (Equal Loot): item %04x layout (%d,%u,%u) taken by slot %d", item, a, b, c, slot);
        return 1;
    }
    if (act == LT_IGNORE) {
        r2_log(W_LOG "PICKUP: dropped item %04x of slot %d is shared, no object here is touched", item, slot);
        return 1;
    }
    unsigned p = player_obj(g_my_slot);
    int r = p && o_putitem ? lt_give(&g_lt, flag, item, count, w_loot_put, (void *)p) : LT_REFUSED;
    static const char *const word[] = {"given", "not given, already was", "not given, the box dropped here too", "NOT given: inventory full or no player"};
    r2_log(W_LOG "LOOT (Equal Loot): slot %d took dropped item %04x x%u: %s", slot, item, count, word[r]);
    return 1;
}

/* ---------------------------------------------------------------- offline campaign: the other local character gets a copy of a world pick-up */
#define LT_PICKUP_SITE 0x6EA565u   /* the one AddItem call of a local pick-up from the world: not the mod's gives, the story or a save load */
#define LT_ADDITEM_FN 0x6EA6A0u
#define LT_CHAR_NATALIA 0x18u

typedef struct { unsigned id[0x22]; int n[0x22]; } lt_bag;

static void lt_read_bag(int inv, lt_bag *bag)
{
    unsigned pi = inv_personal(inv);
    for (unsigned i = 0; i < 0x22; i++) {
        unsigned e = pi ? rd32(pi + 0xC + 4 * i) : 0;
        bag->id[i] = e ? rd32(e + 4) : 0, bag->n[i] = e ? (int)rd32(e + 0xC) : 0;
    }
}

static int lt_total(const lt_bag *bag, unsigned id)
{
    int total = 0;
    for (int i = 0; i < 0x22; i++)
        if (bag->id[i] == id && bag->n[i] > 0) total += bag->n[i];
    return total;
}

/* the other local player of a two-character campaign, 0 when this pick-up is not one to copy */
static unsigned lt_other_local(unsigned picker)
{
    unsigned gm = rd32(0x157AE00), p0 = player_obj(0), p1 = player_obj(1);
    if (mg_online() || menu_loot_mode() != 1 || !gm || !p0 || !p1 || (picker != p0 && picker != p1) || !mg_human(rd32(picker + 0x7920))) return 0;
    unsigned raid[2] = {gm, 0xFFFFFFFFu};
    if (do_call(2, 0x887910, raid, 2) & 0xFF) return 0;
    return picker == p0 ? p1 : p0;
}

/* what the pick-up added (the game may remap the id or split a stack), in the same amount, for the classes the co-op gives to each human */
static void lt_copy_gain(unsigned q, const lt_bag *before, const lt_bag *after)
{
    static const unsigned char b_put[] = {0x83, 0xEC, 0x08, 0x55, 0x8B, 0x6C, 0x24, 0x10};
    static int logs;
    for (int i = 0; i < 0x22; i++) {
        unsigned id = after->id[i], seen = 0;
        for (int k = 0; k < i; k++) seen |= after->id[k] == id;
        int gain = id && !seen ? lt_total(after, id) - lt_total(before, id) : 0;
        if (gain <= 0) continue;
        int cat = p2g_classify_item(id);
        if (!lt_offline_copy(0, 1, 1, !p2g_pickup_consumes_remote(1, cat), cat == P2G_PICK_AMMO, mg_char(q) == LT_CHAR_NATALIA)) continue;
        unsigned char out[16] = {0}, cur[sizeof b_put] = {0};
        if (!o_putitem && (!r2_safe_read((void *)0x6ECE30, cur, sizeof cur) || memcmp(cur, b_put, sizeof cur))) return;
        if (!mg_backup_save()) return;
        ((putitem_t)0x6ECE30)((void *)q, out, (int)id, (unsigned)gain, 0, 0, 0);
        if (logs++ < 120) r2_log(W_LOG "LOOT offline: %04x x%d also for the other character: %s", id, gain, out[0] ? "given" : "NOT given (inventory full)");
    }
}

static int __stdcall lt_pickup(unsigned player, unsigned item, int count, unsigned itemobj, int flag)
{
    unsigned q = lt_other_local(player);
    int inv = q ? (int)(rd32(player + 0x790C) & 0xFF) : 0;
    lt_bag before, after;
    if (q) lt_read_bag(inv, &before);
    int r = ((additem_t)LT_ADDITEM_FN)(player, item, count, itemobj, flag);
    if (q) lt_read_bag(inv, &after), lt_copy_gain(q, &before, &after);
    return r;
}

/* per frame: without a session nothing else watches the pick-ups */
static void lt_frame(void)
{
    static int tried;
    if (tried || mg_online() || menu_loot_mode() != 1 || !r2_text_decrypted()) return;
    tried = 1;
    r2_log(W_LOG "LOOT offline: pick-up watch %s", mg_patch_call(LT_PICKUP_SITE, LT_ADDITEM_FN, (void *)lt_pickup) ? "on" : "off (bytes are not the expected ones)");
}
