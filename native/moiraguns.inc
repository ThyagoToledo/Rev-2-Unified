/* moiraguns.inc: Moira's campaign firearms (p2_guns >= 1; 0 patches nothing; switched in the co-op room and the pause menu). Rules: moiraguns_logic.h.
 * Included by story.inc; online only the PC whose own human is Moira grants (the owner's inventory is the one that counts, invmirror_logic.h),
 * the other PC gets the gun through the ordinary GRANT and equipment replay. Offline (solo / split screen) she gets it whoever controls her,
 * and nothing is sent. The game's own weapon keys / wheel pick among her guns; F9 or R3 + d-pad up: flashlight <-> the last gun used. */
#include "natguns_logic.h"   /* and moiraguns_logic.h */
#include "save_backup.h"

#define MG_LOG "moiraguns: "
#define MG_VK_TOGGLE 0x78                  /* F9: not bound by the mod */
#define MG_PAD_TOGGLE 0x0081u              /* XInput right thumb + d-pad up */
#define MG_VK_LIGHT 'Z'                    /* a gun in her hand: back to the lantern */
#define MG_DIK_LIGHT 0x2C                  /* DIK_Z: hidden from the game while it means that */
#define MG_SLOT1_FN 0x6FB220u              /* FUN_006fb220: the object in weapon slot 1 (+0x73A0) */
#define MG_SUPPORT_FN 0x7015C0u            /* 1 for the support character (role +0x790C == 1) */
#define MG_WHEEL_SITE 0xA18B1Eu            /* the weapon-key input FUN_00A18840 leaves early on that answer */
#define MG_IN_TWO_GUNS 0xA7Fu              /* player input: "the save has two guns", without it the slot keys do nothing */

static int g_mg_hooked, g_mg_tried, g_mg_key_prev, g_mg_logs, g_mg_press_logs;
static int g_mg_did;   /* the mod itself equipped since the last state line */
static unsigned g_mg_light, g_mg_light_hand;   /* what slot 1 and the hand held before a gun came out */
static int g_mg_z_prev, g_mg_z_blocking;
static unsigned g_mg_owner, g_mg_blocked, g_mg_t;
static mg_pending_t g_mg_pend;
static unsigned g_mg_last, g_mg_had, g_mg_back;   /* last gun used; gun in hand while a human held her; gun to give back */
static int g_mg_was_human;

static unsigned mg_char(unsigned p)
{
    unsigned a[1] = {p};
    return p ? do_call(0, 0x403380, a, 1) & 0xFFFF : 0;
}

static int mg_online(void) { return g_cs && cs_active(g_cs); }

static int mg_guns_on(void)
{
    cp_session ss;
    memset(&ss, 0, sizeof ss);
    int on = mg_online();
    if (on) cs_session_get(g_cs, &ss);
    return mg_allowed(on, ss.flags, menu_p2_guns());
}

/* campaign with Claire and Moira, or Barry and Natalia (the names below are the first pair's): never Raid (FUN_00887910) */
static int mg_who(int *moira, int *claire)
{
    int online = mg_online(), net = g_my_slot >= 0 && g_rem_slot >= 0 && g_rem_slot != g_my_slot;
    if (!mg_may_run(1, online, net)) return 0;
    int a = online ? g_my_slot : 0, b = online ? g_rem_slot : 1;
    unsigned gm = rd32(0x157AE00), pa = player_obj(a), pb = player_obj(b);
    if (!gm || !pa || !pb) return 0;
    unsigned r[2] = {gm, 0xFFFFFFFFu};
    if (do_call(2, 0x887910, r, 2) & 0xFF) return 0;
    int m = ng_support_of(mg_char(pa), mg_char(pb));
    if (m < 0) return 0;
    *moira = m ? b : a, *claire = m ? a : b;
    return 1;
}

static int mg_pair(int *moira, int *claire) { return mg_guns_on() && mg_who(moira, claire); }

/* the sInventory index: the session's slot online (as before), the player's role (+0x790C) offline */
static int mg_inv_no(unsigned p, int slot) { return mg_online() ? slot : (int)(rd32(p + 0x790C) & 0xFF); }

/* replaces FUN_006fb220 at the five "pull weapon slot 1 out" sites of the player's own actions */
static __attribute__((thiscall)) unsigned mg_slot1(unsigned p)
{
    unsigned obj = rd32(p + 0x73A0);
    int moira, claire;
    if (!obj || !mg_pair(&moira, &claire) || !ng_armed_char(mg_char(p))) return obj;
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
    int moira, claire, hers = obj && obj != rd32(p + 0x7380) && mg_pair(&moira, &claire) && ng_armed_char(mg_char(p));
    int mine = hers && (mg_online() ? p == player_obj(g_my_slot) : mg_human(rd32(p + 0x7920)));
    if (mine && !g_w_replay && mg_category(mg_char(obj))) {   /* the game's own change: the wheel, a key or the scroll */
        static int drawn_logs;
        unsigned held = equipped_item(p, 1);
        if (held && !mg_category(held)) g_mg_light = held, g_mg_light_hand = mg_hand(p);
        if (drawn_logs++ < 60) r2_log(MG_LOG "wheel: the game puts %04x into her hand (slot 1 was %04x, from exe+%x)", mg_char(obj), held, from);
    }
    if (hers && ng_keeps_gun(mg_char(p)) && mg_is_light(obj)) {
        int gun = mg_category(equipped_item(p, 1)) && mg_hand(p) == 1;
        int keep = mg_keep_gun(mine, gun, 1, w_demo_running() || sc_playing(0xFFFFFFFFu));
        if (gun && logs++ < 60) r2_log(MG_LOG "the game puts the light into her hand (from exe+%x, kind %u, action %u): %s", from, rd32(p + 0x7920), rd32(p + 0x1A54), keep ? "refused, the gun stays" : "let through");
        if (keep) return;
    }
    o_tohand(self, obj, a2, a3);
}

static __attribute__((naked)) void mg_wheel_stub(void);
static void ng_install(void);
static void bn_install(void);
static void ah_install(void);   /* autoheal.inc */

static int mg_patch_call(unsigned site, unsigned expect, void *hook)
{
    unsigned char cur[5] = {0};
    int rel = 0;
    DWORD old = 0;
    if (r2_safe_read((void *)site, cur, 5)) memcpy(&rel, cur + 1, 4);
    if (cur[0] != 0xE8 || site + 5u + (unsigned)rel != expect || !VirtualProtect((void *)site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    rel = (int)((unsigned)hook - (site + 5u));
    memcpy((void *)(site + 1), &rel, 4);
    VirtualProtect((void *)site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)site, 5);
    return 1;
}

static void mg_install(int *ok)
{
    /* call sites in weapon_fire, weapon_ready_begin, weapon_ready_loop, weapon_reload and the draw after an action (0x6C75E1) */
    static const unsigned site[5] = {0x6CB247u, 0x6CBB6Au, 0x6CBEF1u, 0x6CC1BAu, 0x6C75E1u};
    if (g_mg_hooked) { *ok += 5; return; }
    if (!mg_guns_on() || g_mg_tried) return;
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
    if (!mg_patch_call(MG_WHEEL_SITE, MG_SUPPORT_FN, (void *)mg_wheel_stub))
        r2_log(MG_LOG "bytes at %08x are not the expected ones: the weapon keys stay off for her", MG_WHEEL_SITE);
    ng_install();
    bn_install();
    g_mg_hooked = 1, *ok += 5;
    r2_log(MG_LOG "on: weapon keys / wheel, and flashlight <-> gun with F9 or right stick click + d-pad up");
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

#include "natguns.inc"
#include "bench.inc"

static void mg_give_starter(unsigned p, int inv, int cat, const mg_inv_t *before)
{
    unsigned count = 0, ammo = mg_starter_ammo(before, cat, inv_find(inv, mg_ammo_of(cat)) >= 0, &count);
    if (!ammo) return;
    unsigned char out[16] = {0};
    ((putitem_t)0x6ECE30)((void *)p, out, (int)ammo, count, 0, 0, 0);
    r2_log(MG_LOG "starter ammo %04x x%u for her first gun of category %d: %s", ammo, count, cat, out[0] ? "ok" : "REFUSED");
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
    mg_inv_t before;
    mg_read(inv, &before);
    ((putitem_t)0x6ECE30)((void *)p, out, (int)item, 0xFFFFFFFFu, 0, 0, 0);
    if (!out[0]) return 0;
    memcpy(obj, out + 8, 4);
    if (ng_armed_char(mg_char(p)) && ng_wants_ammo(item)) mg_give_starter(p, inv, mg_category(item), &before);
    return 1;   /* slot 1 keeps the flashlight until the toggle draws a gun */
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
    if (mg_char(p) == NG_CHAR_NATALIA) return ng_put_away(p);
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

/* the Z key itself, injected presses included; in_front: only while the game's window is the foreground one */
static int mg_z_down(int in_front)
{
    HWND w = in_front ? testmode_find_window() : NULL;
    int down = (!in_front || (w && GetForegroundWindow() == w)) && (GetAsyncKeyState(MG_VK_LIGHT) & 0x8000);
    return down || inject_vk_down(MG_VK_LIGHT);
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
    r2_log(MG_LOG "ammo: inventory 0%s | inventory 1%s", text[0], text[1]);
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

/* light_only: the Z key, which puts a drawn gun away and never draws one */
static void mg_press(unsigned p, int inv, int human, int scene, int light_only)
{
    char did[120];
    const char *no = mg_refusal(human, game_paused(), scene, (rd32(p + 0x78E8) & 4u) != 0);
    uint32_t ids[0x22];
    for (unsigned i = 0; i < 0x22; i++) ids[i] = item_id_at(inv, i);
    unsigned held = equipped_item(p, 1), drawn = mg_category(held) && mg_hand(p) == 1 ? held : 0;
    unsigned next = light_only ? 0 : mg_toggle(ids, 0x22, drawn, g_mg_last);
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

/* replaces "is this the support character" for the weapon-key input; `in` = that player's input object */
static unsigned __cdecl mg_wheel_gate(unsigned p, unsigned in) __asm__("mg_wheel_gate") __attribute__((used));
static unsigned __cdecl mg_wheel_gate(unsigned p, unsigned in)
{
    unsigned a[1] = {p};
    unsigned support = do_call(2, MG_SUPPORT_FN, a, 1) & 0xFF;
    int moira, claire;
    if (!support || !mg_pair(&moira, &claire) || !ng_armed_char(mg_char(p))) return support;
    int online = mg_online();
    int mine = (!online || p == player_obj(g_my_slot)) && mg_human(rd32(p + 0x7920));
    unsigned q = player_obj(claire);
    unsigned short pb = 0;
    int pad = mine && local_pad(p, !online && mg_human(rd32(q + 0x7920)), &pb) && (pb & MG_PAD_TOGGLE) == MG_PAD_TOGGLE;
    mg_inv_t bag;
    mg_read(mg_inv_no(p, moira), &bag);
    if (!mg_wheel_unlock(mine, bag.cats != 0, pad)) return support;
    unsigned char yes = 1;
    wr(in + MG_IN_TWO_GUNS, &yes, 1);   /* one gun is enough for its own key */
    return 0;
}

/* thiscall site: ecx = player, and FUN_00A18840 keeps its input object in ebp */
static __attribute__((naked)) void mg_wheel_stub(void)
{
    __asm__ volatile("pushl %ebp\n\t"
                     "pushl %ecx\n\t"
                     "calll mg_wheel_gate\n\t"
                     "addl $8, %esp\n\t"
                     "retl");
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

/* remembers the gun in her hand and gives it back when the player returns to her */
static void mg_follow(unsigned p, int inv, int online, int human, int scene)
{
    unsigned back = mg_restore(online, g_mg_was_human, human, g_mg_had);
    g_mg_was_human = human;
    if (back) g_mg_back = back;
    if (!human) g_mg_back = 0;
    if (!human || scene) return;
    if (g_mg_back) {
        int idx = inv_find(inv, g_mg_back);
        if (idx >= 0) mg_hold(p, idx);
        if (g_mg_press_logs++ < 200) r2_log(MG_LOG "back to her: %s %04x", idx >= 0 ? "drew again" : "no longer holds", g_mg_back);
        g_mg_back = 0;
    }
    unsigned held = equipped_item(p, 1), hand = mg_hand(p);
    g_mg_had = mg_remember(g_mg_had, held, hand);
    if (hand == MG_HAND_SLOT1 && mg_category(held)) g_mg_last = held;
}

/* story_equip needs none of the patches, so a save made with a gun in her hand is put right as well */
static void mg_off_tick(unsigned p, int inv, int human, int scene)
{
    static unsigned t, logs;
    unsigned now = GetTickCount(), held = equipped_item(p, 1);
    if (now - t < 500) return;
    t = now;
    const char *no = mg_refusal(1, game_paused(), scene, (rd32(p + 0x78E8) & 4u) != 0);
    if (!mg_off_restore(0, mg_category(held) != 0, scene, no != NULL)) return;
    int ok = mg_light_back(p, inv);
    if (logs++ < 40) r2_log(MG_LOG "switched off: %04x out of slot 1 (%s), %s", held, human ? "the player's" : "the AI's", ok ? "flashlight back" : "the flashlight did not return");
}

static void mg_tick(int scene)
{
    int moira_slot, claire_slot;
    if (!mg_who(&moira_slot, &claire_slot)) return;
    int on = mg_guns_on();
    if (on && !g_mg_hooked) {   /* switched on after the hooks were installed */
        int n = 0;
        mg_install(&n);
    }
    if (on && !g_mg_hooked) return;
    unsigned p = player_obj(moira_slot), q = player_obj(claire_slot), now = GetTickCount();
    int online = mg_online();
    if (on) ng_banks(p, q);
    if (online && (moira_slot != g_my_slot || rd32(p + 0x7920) != 0)) return;   /* only her own PC */
    int inv = mg_inv_no(p, moira_slot), human = online || mg_human(rd32(p + 0x7920));
    if (p != g_mg_owner) g_mg_owner = p, g_mg_blocked = 0, g_mg_light = 0, g_mg_pend.item = 0, g_mg_last = g_mg_had = g_mg_back = 0, g_mg_was_human = human;   /* a new level / retry */
    if (!on) {
        mg_off_tick(p, inv, human, scene);
        return;
    }
    mg_state_log(p);
    mg_follow(p, inv, online, human, scene);
    int two = !online && human && mg_human(rd32(q + 0x7920));
    int down = mg_toggle_down(p, two);
    if (down && !g_mg_key_prev) mg_press(p, inv, human, scene, 0);
    g_mg_key_prev = down;
    /* Z (moiraguns_logic.h mg_light_key / mg_z_block); the block expires by itself when this tick stops running (inject.c) */
    int mine = human && mg_keyboard_ok(two, rd32(p + 0x7924)), z = mine && mg_z_down(1);
    int gun = mg_category(equipped_item(p, 1)) && mg_hand(p) == 1;
    if (mg_light_key(mine, gun, z && !g_mg_z_prev)) {
        mg_press(p, inv, human, scene, 1);
        gun = mg_category(equipped_item(p, 1)) && mg_hand(p) == 1;
    }
    g_mg_z_prev = z;
    g_mg_z_blocking = mg_z_block(g_mg_z_blocking, mine, gun, game_paused(), scene, mg_z_down(0));
    inject_key_block(MG_DIK_LIGHT, g_mg_z_blocking);
    if (!scene && mg_force_light(human, mg_category(equipped_item(p, 1)) != 0)) mg_light_back(p, inv);
    if (now - g_mg_t < 500) return;
    g_mg_t = now;
    mg_inv_t claire, moira;
    mg_read(mg_inv_no(q, claire_slot), &claire);
    mg_read(inv, &moira);
    g_mg_blocked &= ~moira.cats;
    unsigned chr = mg_char(p);
    uint32_t item = ng_item_for(chr, mg_next_grant(&claire, &moira, g_mg_blocked));
    if (chr == NG_CHAR_NATALIA && !g_ng_on) item = 0;
    if (!mg_stable(&g_mg_pend, item, scene, now)) return;
    if (!sb_may_grant(online, !online && mg_backup_save())) return;
    int cat = mg_category(item);
    g_mg_blocked |= 1u << cat;   /* one try; cleared once the gun is seen in her inventory */
    unsigned obj = 0;
    int ok = mg_give(p, inv, item, &obj);
    if (g_mg_logs++ < 60)
        r2_log(MG_LOG "grant%s: the partner has %04x, she gets %04x (category %d), slot 1 now %04x, result %s, object %08x, free gun entries before %d", online ? "" : " (offline)",
               claire.first[cat], item, cat, equipped_item(p, 1), ok ? "ok" : "REFUSED", obj, moira.free_slots);
}

/* per frame (coop_game_frame): without a session the world hooks are not installed, so the patch and the tick come from here */
static void mg_frame(void)
{
    if (mg_online() || !r2_text_decrypted()) return;
    int ok = 0;
    mg_install(&ok);
    ah_install();
    if (game_in_episode()) mg_tick(w_demo_running() || sc_playing(0xFFFFFFFFu) || game_paused());
}
