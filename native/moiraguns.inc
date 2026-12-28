/* moiraguns.inc: Moira's campaign firearms (p2_guns >= 1; 0 patches and does nothing). Rules: moiraguns_logic.h.
 * Included by story.inc; only the PC whose own human is Moira grants (the owner's inventory is the one that counts, invmirror_logic.h),
 * the other PC gets the gun through the ordinary GRANT and equipment replay. F9 or R3 + d-pad up: flashlight <-> gun. */
#include "moiraguns_logic.h"

#define MG_LOG "moiraguns: "
#define MG_VK_TOGGLE 0x78                  /* F9: not bound by the mod */
#define MG_PAD_TOGGLE 0x0081u              /* XInput right thumb + d-pad up */
#define MG_SLOT1_FN 0x6FB220u              /* FUN_006fb220: the object in weapon slot 1 (+0x73A0) */

static int g_mg_hooked, g_mg_gun_mode, g_mg_key_prev, g_mg_logs;
static unsigned g_mg_owner, g_mg_blocked, g_mg_t;
static mg_pending_t g_mg_pend;

static unsigned mg_char(unsigned p)
{
    unsigned a[1] = {p};
    return p ? do_call(0, 0x403380, a, 1) & 0xFFFF : 0;
}

/* campaign co-op with Claire and Moira: never Raid (FUN_00887910), Barry's part or single player */
static int mg_active(void)
{
    if (!menu_p2_guns() || !g_cs || !cs_active(g_cs) || g_my_slot < 0 || g_rem_slot < 0 || g_rem_slot == g_my_slot) return 0;
    unsigned gm = rd32(0x157AE00), me = player_obj(g_my_slot), other = player_obj(g_rem_slot);
    if (!gm || !me || !other) return 0;
    unsigned a[2] = {gm, 0xFFFFFFFFu};
    if (do_call(2, 0x887910, a, 2) & 0xFF) return 0;
    unsigned m = mg_char(me), o = mg_char(other);
    return (m == MG_CHAR_MOIRA && o == MG_CHAR_CLAIRE) || (m == MG_CHAR_CLAIRE && o == MG_CHAR_MOIRA);
}

/* replaces FUN_006fb220 at the five "pull weapon slot 1 out" sites of the player's own actions */
static __attribute__((thiscall)) unsigned mg_slot1(unsigned p)
{
    unsigned obj = rd32(p + 0x73A0);
    if (!obj || !mg_active() || mg_char(p) != MG_CHAR_MOIRA) return obj;
    return mg_slot1_visible(p == player_obj(g_my_slot), g_mg_gun_mode) ? obj : 0;
}

static void mg_install(int *ok)
{
    /* call sites in weapon_fire, weapon_ready_begin, weapon_ready_loop, weapon_reload and the draw after an action (0x6C75E1) */
    static const unsigned site[5] = {0x6CB247u, 0x6CBB6Au, 0x6CBEF1u, 0x6CC1BAu, 0x6C75E1u};
    if (!menu_p2_guns()) return;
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
    g_mg_hooked = 1, *ok += 5;
    r2_log(MG_LOG "on: flashlight <-> gun with F9 or right stick click + d-pad up");
}

/* the game's own PutItem through the mod's hook (never story_put): the partner gets it as a story GRANT */
static int mg_give(unsigned p, int slot, unsigned item, unsigned *obj)
{
    unsigned char out[16];
    memset(out, 0, sizeof out);
    *obj = 0;
    if (!o_putitem || inv_find(slot, item) >= 0) return 0;
    h_putitem((void *)p, out, (int)item, 0xFFFFFFFFu, 0, 0, 0);
    if (!out[0]) return 0;
    memcpy(obj, out + 8, 4);
    int idx = inv_find(slot, item);
    if (idx >= 0 && !equipped_item(p, 1)) story_equip(p, idx, 1, 0);   /* into slot 1, not into her hand: item[] and the puppet follow */
    return 1;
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

static void mg_toggle(unsigned p)
{
    int down = 0;
    unsigned short pb = 0;
    short lx = 0, ly = 0;
    HWND w = testmode_find_window();
    if (w && GetForegroundWindow() == w && (GetAsyncKeyState(MG_VK_TOGGLE) & 0x8000)) down = 1;
    if (inject_vk_down(MG_VK_TOGGLE)) down = 1;
    if (testmode_pad_snapshot(&pb, &lx, &ly) && (pb & MG_PAD_TOGGLE) == MG_PAD_TOGGLE) down = 1;
    int edge = down && !g_mg_key_prev;
    g_mg_key_prev = down;
    if (!edge || game_paused() || (rd32(p + 0x78E8) & 4u)) return;   /* not while aiming */
    unsigned a[1] = {p};
    int want = (do_call(3, 0x6FB060, a, 1) & 0xFF) != 1;   /* from the hand: the game's own menu can change it too */
    if (want) {
        unsigned id = equipped_item(p, 1);
        int idx = id ? inv_find(g_my_slot, id) : -1;
        if (idx < 0) return;
        story_equip(p, idx, 1, 1);
    } else {
        story_equip(p, 0, 4, 1);
    }
    g_mg_gun_mode = want;
    if (g_mg_logs++ < 60) r2_log(MG_LOG "toggle: %s (slot 1 holds %04x)", want ? "gun" : "flashlight", equipped_item(p, 1));
}

static void mg_tick(int scene)
{
    if (!g_mg_hooked || !mg_active()) return;
    unsigned p = player_obj(g_my_slot), now = GetTickCount();
    if (mg_char(p) != MG_CHAR_MOIRA || rd32(p + 0x7920) != 0) return;   /* only her own PC */
    if (p != g_mg_owner) g_mg_owner = p, g_mg_blocked = 0, g_mg_gun_mode = 0, g_mg_pend.item = 0;   /* a new level / retry */
    if (!scene) mg_toggle(p);
    if (now - g_mg_t < 500) return;
    g_mg_t = now;
    mg_inv_t claire, moira;
    mg_read(g_rem_slot, &claire);
    mg_read(g_my_slot, &moira);
    g_mg_blocked &= ~moira.cats;
    uint32_t item = mg_next_grant(&claire, &moira, g_mg_blocked);
    if (!mg_stable(&g_mg_pend, item, scene, now)) return;
    int cat = mg_category(item);
    g_mg_blocked |= 1u << cat;   /* one try; cleared once the gun is seen in her inventory */
    unsigned obj = 0;
    int ok = mg_give(p, g_my_slot, item, &obj);
    if (g_mg_logs++ < 60)
        r2_log(MG_LOG "grant: Claire has %04x, Moira gets %04x (category %d), slot 1 now %04x, result %s, object %08x, free gun entries before %d",
               claire.first[cat], item, cat, equipped_item(p, 1), ok ? "ok" : "REFUSED", obj, moira.free_slots);
}
