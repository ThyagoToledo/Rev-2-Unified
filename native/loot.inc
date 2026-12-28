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
