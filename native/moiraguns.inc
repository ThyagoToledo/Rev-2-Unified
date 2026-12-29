/* moiraguns.inc: Moira's campaign firearms (p2_guns >= 1; 0 patches and does nothing). Rules: moiraguns_logic.h.
 * Included by story.inc; online only the PC whose own human is Moira grants (the owner's inventory is the one that counts, invmirror_logic.h),
 * the other PC gets the gun through the ordinary GRANT and equipment replay. Offline (solo / split screen) she gets it whoever controls her,
 * and nothing is sent. F9 or R3 + d-pad up: flashlight -> each of her guns -> flashlight. */
#include "moiraguns_logic.h"
#include "save_backup.h"

#define MG_LOG "moiraguns: "
#define MG_VK_TOGGLE 0x78                  /* F9: not bound by the mod */
#define MG_PAD_TOGGLE 0x0081u              /* XInput right thumb + d-pad up */
#define MG_SLOT1_FN 0x6FB220u              /* FUN_006fb220: the object in weapon slot 1 (+0x73A0) */

static int g_mg_hooked, g_mg_tried, g_mg_key_prev, g_mg_logs, g_mg_press_logs;
static int g_mg_did;   /* the mod itself equipped since the last state line */
static unsigned g_mg_light, g_mg_light_hand;   /* what slot 1 and the hand held before a gun came out */
static unsigned g_mg_owner, g_mg_blocked, g_mg_t;
static mg_pending_t g_mg_pend;

static unsigned mg_char(unsigned p)
{
    unsigned a[1] = {p};
    return p ? do_call(0, 0x403380, a, 1) & 0xFFFF : 0;
}

static int mg_online(void) { return g_cs && cs_active(g_cs); }

/* campaign with Claire and Moira: never Raid (FUN_00887910) or Barry's part */
static int mg_pair(int *moira, int *claire)
{
    int online = mg_online(), net = g_my_slot >= 0 && g_rem_slot >= 0 && g_rem_slot != g_my_slot;
    if (!mg_may_run(menu_p2_guns(), online, net)) return 0;
    int a = online ? g_my_slot : 0, b = online ? g_rem_slot : 1;
    unsigned gm = rd32(0x157AE00), pa = player_obj(a), pb = player_obj(b);
    if (!gm || !pa || !pb) return 0;
    unsigned r[2] = {gm, 0xFFFFFFFFu};
    if (do_call(2, 0x887910, r, 2) & 0xFF) return 0;
    int m = mg_moira_of(mg_char(pa), mg_char(pb));
    if (m < 0) return 0;
    *moira = m ? b : a, *claire = m ? a : b;
    return 1;
}

/* the sInventory index: the session's slot online (as before), the player's role (+0x790C) offline */
static int mg_inv_no(unsigned p, int slot) { return mg_online() ? slot : (int)(rd32(p + 0x790C) & 0xFF); }

/* replaces FUN_006fb220 at the five "pull weapon slot 1 out" sites of the player's own actions */
static __attribute__((thiscall)) unsigned mg_slot1(unsigned p)
{
    unsigned obj = rd32(p + 0x73A0);
    int moira, claire;
    if (!obj || !mg_pair(&moira, &claire) || mg_char(p) != MG_CHAR_MOIRA) return obj;
    int mine = mg_online() ? p == player_obj(g_my_slot) : mg_human(rd32(p + 0x7920));
    return mg_slot1_visible(mine, mg_category(equipped_item(p, 1)) != 0) ? obj : 0;
}

/* FUN_006fb060: 1..3 the hand holds that weapon slot, 4 the light (class 0x8000), 0 anything else */
static unsigned mg_hand(unsigned p)
{
    unsigned a[1] = {p};
    return do_call(3, 0x6FB060, a, 1) & 0xFF;
}

static int mg_is_light(unsigned obj)
{
    unsigned fn = obj ? rd32(rd32(obj) + 0x1F8) : 0, a[1] = {obj};
    return fn > 0x400000 && fn < 0x1400000 && do_call(2, fn, a, 1) == 0x8000u;
}

typedef void(__attribute__((thiscall)) *tohand_t)(void *self, unsigned obj, unsigned a2, unsigned a3);
static tohand_t o_tohand;

/* FUN_006f1a30(player [this], object, a, b): everything the game puts into a hand passes here */
static __attribute__((thiscall)) void h_tohand(void *self, unsigned obj, unsigned a2, unsigned a3)
{
    static int logs;
    unsigned p = (unsigned)self, from = (unsigned)__builtin_return_address(0) - 0x400000;
    int moira, claire;
    if (obj && obj != rd32(p + 0x7380) && mg_pair(&moira, &claire) && mg_char(p) == MG_CHAR_MOIRA && mg_is_light(obj)) {
        int mine = mg_online() ? p == player_obj(g_my_slot) : mg_human(rd32(p + 0x7920));
        int gun = mg_category(equipped_item(p, 1)) && mg_hand(p) == 1;
        int keep = mg_keep_gun(mine, gun, 1, w_demo_running() || sc_playing(0xFFFFFFFFu));
        if (gun && logs++ < 60) r2_log(MG_LOG "the game puts the light into her hand (from exe+%x, kind %u, action %u): %s", from, rd32(p + 0x7920), rd32(p + 0x1A54), keep ? "refused, the gun stays" : "let through");
        if (keep) return;
    }
    o_tohand(self, obj, a2, a3);
}

static void mg_install(int *ok)
{
    /* call sites in weapon_fire, weapon_ready_begin, weapon_ready_loop, weapon_reload and the draw after an action (0x6C75E1) */
    static const unsigned site[5] = {0x6CB247u, 0x6CBB6Au, 0x6CBEF1u, 0x6CC1BAu, 0x6C75E1u};
    if (g_mg_hooked) { *ok += 5; return; }
    if (!menu_p2_guns() || g_mg_tried) return;
    g_mg_tried = 1;
    for (int i = 0; i < 5; i++) {
        unsigned char cur[5] = {0};
        int rel = 0;
        if (r2_safe_read((void *)site[i], cur, 5)) memcpy(&rel, cur + 1, 4);
        if (cur[0] != 0xE8 || site[i] + 5u + (unsigned)rel != MG_SLOT1_FN) {
            r2_log(MG_LOG "bytes at %08x are not the expected ones: Moira stays unarmed", site[i]);
            return;
        }
    }
    for (int i = 0; i < 5; i++) {
        DWORD old = 0;
        if (!VirtualProtect((void *)site[i], 5, PAGE_EXECUTE_READWRITE, &old)) return;
        int rel = (int)((unsigned)mg_slot1 - (site[i] + 5u));
        memcpy((void *)(site[i] + 1), &rel, 4);
        VirtualProtect((void *)site[i], 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), (void *)site[i], 5);
    }
    static const unsigned char b_hand[] = {0xA1, 0x20, 0xD1, 0x57, 0x01};   /* mov eax, [0x157d120] */
    void *t = w_tramp(0x6F1A30, b_hand, 5);
    if (t) o_tohand = (tohand_t)t, w_jmp(0x6F1A30, 5, (void *)h_tohand);
    else r2_log(MG_LOG "bytes at 006f1a30 are not the expected ones: the game may take a drawn gun back");
    g_mg_hooked = 1, *ok += 5;
    r2_log(MG_LOG "on: flashlight <-> gun with F9 or right stick click + d-pad up");
}

/* the game's own PutItem, through the mod's hook when it is installed (never story_put): online the partner gets it as a story GRANT,
 * offline the hook sends nothing */
static int mg_give(unsigned p, int inv, unsigned item, unsigned *obj)
{
    static const unsigned char b_put[] = {0x83, 0xEC, 0x08, 0x55, 0x8B, 0x6C, 0x24, 0x10};
    unsigned char out[16], cur[sizeof b_put] = {0};
    memset(out, 0, sizeof out);
    *obj = 0;
    if (inv_find(inv, item) >= 0) return 0;
    if (!o_putitem && (!r2_safe_read((void *)0x6ECE30, cur, sizeof cur) || memcmp(cur, b_put, sizeof cur))) return 0;
    ((putitem_t)0x6ECE30)((void *)p, out, (int)item, 0xFFFFFFFFu, 0, 0, 0);
    if (!out[0]) return 0;
    memcpy(obj, out + 8, 4);
    return 1;   /* slot 1 keeps the flashlight until the toggle draws a gun */
}

static void mg_read(int slot, mg_inv_t *inv)
{
    memset(inv, 0, sizeof *inv);
    unsigned pi = inv_personal(slot);
    for (unsigned i = 0; pi && i < 0x22; i++) {
        mg_inv_add(inv, item_id_at(slot, i));
        if (i >= MG_GUN_FIRST && i < MG_GUN_END && !rd32(pi + 0xC + 4 * i)) inv->free_slots++;
    }
}

static void mg_hold(unsigned p, int idx)
{
    g_mg_did = 1;
    story_equip(p, idx, 1, 0);   /* slot 1: aim / fire / reload pull it from there */
    story_equip(p, idx, 1, 1);   /* and into the hand */
}

/* slot 1 and the hand back as the base game had them */
static int mg_light_back(unsigned p, int inv)
{
    unsigned light = g_mg_light ? g_mg_light : MG_LIGHT_ITEM, hand = g_mg_light ? g_mg_light_hand : 4;
    int idx = inv_find(inv, light);
    if (idx < 0) return 0;
    g_mg_did = 1;
    story_equip(p, idx, 1, 0);
    if (hand == 4) story_equip(p, 0, 4, 1);   /* type 4 = the light (FUN_006FB7F0) into the hand */
    else if (hand == 1) story_equip(p, idx, 1, 1);
    else story_equip(p, -1, 0, 1);
    return equipped_item(p, 1) == light;
}

/* this player's pad: any pad alone; in split screen only its own seat's (cPadEx +0x858 = its cPad, +0xC = the pad number) */
static int local_pad(unsigned p, int two_humans, unsigned short *pb)
{
    short lx = 0, ly = 0;
    if (!two_humans) return testmode_pad_snapshot(pb, &lx, &ly);
    unsigned in = rd32(p + 0x78E0), pd = in ? rd32(in + 0x4C0) : 0;
    if (!pd || rd32(pd) != PADSEAT_CPADEX_VT || rd32(pd + 0x858) != PADSEAT_CPAD_VT) return 0;
    return testmode_pad_user(rd32(pd + 0x858 + 0xC), pb);
}

static int mg_toggle_down(unsigned p, int two_humans)
{
    unsigned short pb = 0;
    int down = 0;
    if (mg_keyboard_ok(two_humans, rd32(p + 0x7924))) {
        HWND w = testmode_find_window();
        if (w && GetForegroundWindow() == w && (GetAsyncKeyState(MG_VK_TOGGLE) & 0x8000)) down = 1;
        if (inject_vk_down(MG_VK_TOGGLE)) down = 1;
    }
    if (local_pad(p, two_humans, &pb) && (pb & MG_PAD_TOGGLE) == MG_PAD_TOGGLE) down = 1;
    return down;
}

/* loaded rounds and reserve sit in each role's own inventory (entry +0xC): both printed, to see them move apart */
static void mg_ammo_log(void)
{
    static int logs;
    if (logs++ >= 40) return;
    char text[2][200];
    for (int n = 0; n < 2; n++) {
        unsigned pi = inv_personal(n);
        int k = 0;
        text[n][0] = 0;
        for (unsigned i = 0; pi && i < 0x22 && k < (int)sizeof text[n] - 24; i++) {
            unsigned it = rd32(pi + 0xC + 4 * i), id = it ? rd32(it + 4) : 0;
            if (mg_category(id) || (id >> 8) == 2) k += snprintf(text[n] + k, sizeof text[n] - k, " [%u]%04x=%d", i, id, (int)rd32(it + 0xC));
        }
    }
    r2_log(MG_LOG "ammo: inventory 0 (Claire)%s | inventory 1 (Moira)%s", text[0], text[1]);
}

/* one line whenever slot 1, the hand or who controls her changes: whether the mod did it */
static void mg_state_log(unsigned p)
{
    static unsigned last[3] = {~0u, ~0u, ~0u}, logs;
    unsigned now[3] = {equipped_item(p, 1), mg_hand(p), rd32(p + 0x7920)};
    if (memcmp(now, last, sizeof now) && logs++ < 150)
        r2_log(MG_LOG "state: slot 1 %04x, hand %u, kind %u, action %u (%s)", now[0], now[1], now[2], rd32(p + 0x1A54), g_mg_did ? "the mod" : "the game");
    memcpy(last, now, sizeof now);
    g_mg_did = 0;
}

static void mg_press(unsigned p, int inv, int human, int scene)
{
    char did[120];
    const char *no = mg_refusal(human, game_paused(), scene, (rd32(p + 0x78E8) & 4u) != 0);
    uint32_t ids[0x22];
    for (unsigned i = 0; i < 0x22; i++) ids[i] = item_id_at(inv, i);
    unsigned held = equipped_item(p, 1), drawn = mg_category(held) && mg_hand(p) == 1 ? held : 0;
    unsigned next = mg_cycle(ids, 0x22, drawn);
    if (no)
        snprintf(did, sizeof did, "refused: %s", no);
    else if (next) {
        if (held && !mg_category(held)) g_mg_light = held, g_mg_light_hand = mg_hand(p);
        mg_hold(p, inv_find(inv, next));
        int ok = equipped_item(p, 1) == next && mg_hand(p) == 1;
        snprintf(did, sizeof did, "%s %04x", ok ? "drew" : "refused: the equip had no effect for", next);
    } else if (mg_category(held))
        snprintf(did, sizeof did, "%s", mg_light_back(p, inv) ? "back to the flashlight" : "refused: the flashlight did not return to slot 1");
    else
        snprintf(did, sizeof did, "refused: no firearm in her inventory");
    if (g_mg_press_logs++ < 200) r2_log(MG_LOG "toggle: %s (slot 1 now %04x, hand %u)", did, equipped_item(p, 1), mg_hand(p));
    mg_ammo_log();
}

/* once per game run, before the first offline grant; no copy, no gun */
static int mg_backup_save(void)
{
    static int done, logs;
    if (done) return 1;
    char steam[MAX_PATH] = {0}, src[MAX_PATH * 2], dir[MAX_PATH * 2], dst[MAX_PATH * 2];
    DWORD user = 0, ns = sizeof steam, nu = sizeof user;
    RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", "SteamPath", RRF_RT_REG_SZ, NULL, steam, &ns);
    RegGetValueA(HKEY_CURRENT_USER, "Software\\Valve\\Steam\\ActiveProcess", "ActiveUser", RRF_RT_REG_DWORD, NULL, &user, &nu);
    SYSTEMTIME t;
    GetLocalTime(&t);
    const char *why = NULL;
    DWORD err = 0;
    if (!sb_source_path(src, sizeof src, steam, user)) why = "no Steam path or user in the registry";
    else if (!sb_dest_path(dir, dst, sizeof dst, menu_ini_path(), &t)) why = "no settings folder";
    else {
        CreateDirectoryA(dir, NULL);
        if ((err = sb_copy(src, dst)) != 0) why = "the copy failed";
    }
    if (why) {
        if (logs++ < 10) r2_log(MG_LOG "no gun offline: the save was not backed up (%s, error %lu)", why, (unsigned long)err);
        return 0;
    }
    r2_log(MG_LOG "solo save copied to %s", dst);
    return done = 1;
}

static void mg_tick(int scene)
{
    int moira_slot, claire_slot;
    if (!g_mg_hooked || !mg_pair(&moira_slot, &claire_slot)) return;
    unsigned p = player_obj(moira_slot), q = player_obj(claire_slot), now = GetTickCount();
    int online = mg_online();
    if (online && (moira_slot != g_my_slot || rd32(p + 0x7920) != 0)) return;   /* only her own PC */
    if (p != g_mg_owner) g_mg_owner = p, g_mg_blocked = 0, g_mg_light = 0, g_mg_pend.item = 0;   /* a new level / retry */
    int inv = mg_inv_no(p, moira_slot), human = online || mg_human(rd32(p + 0x7920));
    mg_state_log(p);
    int down = mg_toggle_down(p, !online && human && mg_human(rd32(q + 0x7920)));
    if (down && !g_mg_key_prev) mg_press(p, inv, human, scene);
    g_mg_key_prev = down;
    if (!scene && mg_force_light(human, mg_category(equipped_item(p, 1)) != 0)) mg_light_back(p, inv);
    if (now - g_mg_t < 500) return;
    g_mg_t = now;
    mg_inv_t claire, moira;
    mg_read(mg_inv_no(q, claire_slot), &claire);
    mg_read(inv, &moira);
    g_mg_blocked &= ~moira.cats;
    uint32_t item = mg_next_grant(&claire, &moira, g_mg_blocked);
    if (!mg_stable(&g_mg_pend, item, scene, now)) return;
    if (!sb_may_grant(online, !online && mg_backup_save())) return;
    int cat = mg_category(item);
    g_mg_blocked |= 1u << cat;   /* one try; cleared once the gun is seen in her inventory */
    unsigned obj = 0;
    int ok = mg_give(p, inv, item, &obj);
    if (g_mg_logs++ < 60)
        r2_log(MG_LOG "grant%s: Claire has %04x, Moira gets %04x (category %d), slot 1 now %04x, result %s, object %08x, free gun entries before %d", online ? "" : " (offline)",
               claire.first[cat], item, cat, equipped_item(p, 1), ok ? "ok" : "REFUSED", obj, moira.free_slots);
}

/* per frame (coop_game_frame): without a session the world hooks are not installed, so the patch and the tick come from here */
static void mg_frame(void)
{
    if (mg_online() || !menu_p2_guns() || !r2_text_decrypted()) return;
    int ok = 0;
    mg_install(&ok);
    if (game_in_episode()) mg_tick(w_demo_running() || sc_playing(0xFFFFFFFFu) || game_paused());
}
