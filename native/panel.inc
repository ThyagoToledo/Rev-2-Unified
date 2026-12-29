/* panel.inc: the panels of the campaign, F6 help, F10 items, F11 skills (skills.inc), F12 debug (debugpanel.inc), one at a time
 * (rules: panel_logic.h; drawing: panel_draw.inc). Included by coop3.c after downed.inc. F10:
 * Cheats start off at every launch and are never written to the ini. Off in Raid. In co-op only this PC's own character; what changes in its inventory reaches the partner
 * through the inventory mirror. Offline the save is copied before the first change (mg_backup_save). */
#include "panel_logic.h"
#include "help_logic.h"
#include "report_logic.h"

#define PN_LOG "panel: "
#define PN_HP_SLOT 0xB0u             /* vtable slot 44 of every uPl* class: the HP subtraction */
#define PN_HP_SUB 0x715020u

static pn_input_t g_pn_in;
static pn_menu_t g_pn_menu;
static int g_pn_god, g_pn_inf, g_pn_target;
static unsigned g_pn_ctrl[2];        /* the player objects the cheats act on this pass */
static int g_pn_slot[2], g_pn_n;
static unsigned g_pn_kind[2];
static struct { const pn_item *item; unsigned player; int slot; uint32_t start; } g_pn_pend;
static char g_pn_status[160];
static SRWLOCK g_pn_lock = SRWLOCK_INIT;
static pn_view g_pn_view;
static int g_pn_shown;

int pn_view_get(pn_view *out)
{
    AcquireSRWLockShared(&g_pn_lock);
    int shown = g_pn_shown;
    if (shown) *out = g_pn_view;
    ReleaseSRWLockShared(&g_pn_lock);
    return shown;
}

#include "panel_load.inc"

static void pn_say(const char *what, int reason)
{
    if (what) snprintf(g_pn_status, sizeof g_pn_status, "%s: %s", what, pn_reason_text(reason));
    else snprintf(g_pn_status, sizeof g_pn_status, "%s", pn_reason_text(reason));
    r2_log(PN_LOG "%s", g_pn_status);
}

/* ---- god mode: the HP subtraction is a virtual call, so the class vtable is redirected; world.inc's inline hook on the function itself stays underneath ---- */
static int pn_god_blocks(unsigned p)
{
    return g_pn_god && p && ((g_pn_n > 0 && g_pn_ctrl[0] == p) || (g_pn_n > 1 && g_pn_ctrl[1] == p));
}

static __attribute__((thiscall)) void pn_subhp(void *self, int amount)
{
    if (amount > 0 && pn_god_blocks((unsigned)self)) return;
    ((psub_t)PN_HP_SUB)(self, amount);
}

static int pn_hook_hp(unsigned p)
{
    unsigned vt = rd32(p), cur = 0, mine = (unsigned)pn_subhp;
    if (!vt || !r2_safe_read((void *)(vt + PN_HP_SLOT), &cur, 4)) return 0;
    if (cur == mine) return 1;
    DWORD old = 0;
    if (cur != PN_HP_SUB || !VirtualProtect((void *)(vt + PN_HP_SLOT), 4, PAGE_READWRITE, &old)) return 0;
    *(volatile unsigned *)(vt + PN_HP_SLOT) = mine;
    VirtualProtect((void *)(vt + PN_HP_SLOT), 4, old, &old);
    return 1;
}

/* ---- the game ---- */
static int pn_raid(void)
{
    unsigned a[2] = {rd32(0x157AE00), 0xFFFFFFFFu};
    return !a[0] || (do_call(2, 0x887910, a, 2) & 0xFF);
}

static void pn_collect(void)
{
    unsigned chr[2], kind[2], p[2];
    int list[2];
    for (int s = 0; s < 2; s++) {
        p[s] = player_obj(s);
        chr[s] = mg_char(p[s]), kind[s] = p[s] ? rd32(p[s] + 0x7920) : 2;
        g_pn_kind[s] = kind[s];
    }
    int n = pn_targets(chr, kind, mg_online(), g_my_slot, list);
    for (int i = 0; i < n; i++) g_pn_slot[i] = list[i], g_pn_ctrl[i] = p[list[i]];
    g_pn_n = n;
    if (g_pn_target >= n) g_pn_target = 0;
}

static int pn_may_write_inventory(void) { return sb_may_grant(mg_online(), !mg_online() && mg_backup_save()); }

/* rounds of every gun and ammo stack of one character; returns how many entries changed */
static int pn_refill(unsigned p, int slot)
{
    unsigned pi = inv_personal(mg_inv_no(p, slot));
    int changed = 0;
    for (unsigned i = 0; pi && i < 0x22; i++) {
        unsigned e = rd32(pi + 0xC + 4 * i);
        if (!e) continue;
        int v = pn_refill_value(rd32(e + 4), (int)rd32(e + 0xC), (int)rd32(e + 0x10));
        if (v >= 0) wr(e + 0xC, &v, 4), changed++;
    }
    return changed;
}

static int pn_free_gun_slots(int inv)
{
    unsigned pi = inv_personal(inv);
    int n = 0;
    for (unsigned i = MG_GUN_FIRST; pi && i < MG_GUN_END; i++)
        if (!rd32(pi + 0xC + 4 * i)) n++;
    return n;
}

static int pn_check(const pn_item *it, unsigned p, int slot)
{
    int inv = mg_inv_no(p, slot);
    if (!inv_personal(inv)) return PN_R_NO_TARGET;
    if (!pn_alive((int)rd32(p + 0x1A08), rd32(p + 0x1A54))) return PN_R_DEAD;
    return pn_refuse(it, mg_char(p), menu_p2_guns(), inv_find(inv, it->id) >= 0, pn_free_gun_slots(inv));
}

static int pn_put(const pn_item *it, unsigned p, int slot)
{
    static const unsigned char b_put[] = {0x83, 0xEC, 0x08, 0x55, 0x8B, 0x6C, 0x24, 0x10};
    int r = pn_check(it, p, slot);
    if (r != PN_OK) return r;
    if (it->kind == PN_GUN) {
        unsigned obj = 0;
        return mg_give(p, mg_inv_no(p, slot), it->id, &obj) ? PN_OK : PN_R_GAME;
    }
    unsigned char out[16] = {0}, cur[sizeof b_put] = {0};
    if (!o_putitem && (!r2_safe_read((void *)0x6ECE30, cur, sizeof cur) || memcmp(cur, b_put, sizeof cur))) return PN_R_GAME;
    ((putitem_t)0x6ECE30)((void *)p, out, (int)it->id, it->count, 0, 0, 0);
    return out[0] ? PN_OK : PN_R_GAME;
}

static int pn_arc_exists(unsigned arc)
{
    char path[MAX_PATH + 64];
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return 0;
    char *cut = strrchr(path, '\\');
    if (!cut) return 0;
    snprintf(cut + 1, sizeof path - (size_t)(cut + 1 - path), "nativePCNext\\arc\\DX9NEXT\\uWp%04u.arc", arc);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

/* the item's result on the status line; a given one says who got it */
static void pn_done(const pn_item *it, unsigned p, int r)
{
    if (r != PN_OK) { pn_say(it->name, r); return; }
    pn_given_text(g_pn_status, sizeof g_pn_status, it->name, pn_char_name(mg_char(p)));
    r2_log(PN_LOG "%s", g_pn_status);
    r2_event("Painel: %s", g_pn_status);
}

static void pn_give(const pn_item *it)
{
    if (!g_pn_n) { pn_say(it->name, PN_R_NO_TARGET); return; }
    if (g_pn_pend.item) { pn_say(it->name, PN_R_BUSY); return; }
    unsigned p = g_pn_ctrl[g_pn_target];
    int slot = g_pn_slot[g_pn_target], r = pn_check(it, p, slot);
    if (r == PN_OK && !pn_may_write_inventory()) r = PN_R_BACKUP;
    if (r == PN_OK && it->arc) {
        char missing[96];
        if (!pn_arc_exists(it->arc)) r = PN_R_FILE;
        else if (!pn_loader_ok()) r = PN_R_LOAD;
        else {   /* a unit whose arc is not loaded in this stage can hang the game: load it the game's way first */
            g_pn_pend.item = it, g_pn_pend.player = p, g_pn_pend.slot = slot, g_pn_pend.start = GetTickCount();
            snprintf(g_pn_status, sizeof g_pn_status, "Carregando %s...", it->name);
            pn_res_check(pn_item_key(it->id), 1, missing, sizeof missing);
            return;
        }
    }
    if (r == PN_OK) r = pn_put(it, p, slot);
    pn_done(it, p, r);
}

static void pn_pending_step(void)
{
    const pn_item *it = g_pn_pend.item;
    if (!it) return;
    if (player_obj(g_pn_pend.slot) != g_pn_pend.player) { g_pn_pend.item = NULL; return; }
    char missing[96];
    if (!pn_res_check(pn_item_key(it->id), 0, missing, sizeof missing)) {
        if (GetTickCount() - g_pn_pend.start <= PN_LOAD_TIMEOUT_MS) return;
        g_pn_pend.item = NULL;
        r2_log(PN_LOG "failed to load %s for %s: still missing %s", it->name, pn_char_name(mg_char(g_pn_pend.player)), missing);
        pn_say(it->name, PN_R_LOAD);
        return;
    }
    g_pn_pend.item = NULL;
    pn_done(it, g_pn_pend.player, pn_put(it, g_pn_pend.player, g_pn_pend.slot));
}

static void pn_action(int action, const pn_item *it)
{
    unsigned p = g_pn_n ? g_pn_ctrl[g_pn_target] : 0;
    switch (action) {
    case PN_A_CLOSE: pn_input_close(&g_pn_in); break;
    case PN_A_TARGET_PREV:
    case PN_A_TARGET_NEXT:
        if (g_pn_n) g_pn_target = (g_pn_target + (action == PN_A_TARGET_NEXT ? 1 : g_pn_n - 1)) % g_pn_n;
        break;
    case PN_A_GOD:
        g_pn_god = !g_pn_god;
        r2_log(PN_LOG "god %d", g_pn_god);
        r2_event("Imortalidade %s", g_pn_god ? "ligada" : "desligada");
        break;
    case PN_A_INF:
        if (!g_pn_inf && !pn_may_write_inventory()) { pn_say("Munição infinita", PN_R_BACKUP); break; }
        g_pn_inf = !g_pn_inf;
        r2_log(PN_LOG "infinite ammo %d", g_pn_inf);
        r2_event("Munição infinita %s", g_pn_inf ? "ligada" : "desligada");
        break;
    case PN_A_HEAL: {
        if (!p || !pn_alive((int)rd32(p + 0x1A08), rd32(p + 0x1A54))) { pn_say("Curar", p ? PN_R_DEAD : PN_R_NO_TARGET); break; }
        int v = pn_heal_value((int)rd32(p + 0x1A08), (int)rd32(p + 0x1A0C), rd32(p + 0x1A54));
        if (v > 0) wr(p + 0x1A08, &v, 4);
        pn_say("Curar", PN_OK);
        r2_event("Painel: %s curado", pn_char_name(mg_char(p)));
        break;
    }
    case PN_A_FILL:
        if (!p) pn_say("Encher", PN_R_NO_TARGET);
        else if (!pn_may_write_inventory()) pn_say("Encher", PN_R_BACKUP);
        else {
            snprintf(g_pn_status, sizeof g_pn_status, "Encher: %d pilhas completadas", pn_refill(p, g_pn_slot[g_pn_target]));
            r2_event("Painel: munição de %s completada", pn_char_name(mg_char(p)));
        }
        break;
    case PN_A_GIVE:
        if (it) pn_give(it);
        break;
    }
}

static void pn_cheats(void)
{
    for (int i = 0; i < g_pn_n; i++) {
        unsigned p = g_pn_ctrl[i];
        if (g_pn_god) {
            if (!pn_hook_hp(p)) {
                g_pn_god = 0;
                snprintf(g_pn_status, sizeof g_pn_status, "Imortalidade indisponível nesta versão do jogo");
                r2_log(PN_LOG "vtable slot of player %08x is not the expected one: god mode off", p);
                continue;
            }
            int v = pn_heal_value((int)rd32(p + 0x1A08), (int)rd32(p + 0x1A0C), rd32(p + 0x1A54));
            if (v > 0) wr(p + 0x1A08, &v, 4);
        }
        if (!g_pn_inf || game_paused()) continue;
        if (pn_may_write_inventory()) pn_refill(p, g_pn_slot[i]);
        else g_pn_inf = 0, pn_say("Munição infinita", PN_R_BACKUP);
    }
}

#include "skills.inc"
#include "debugpanel.inc"

/* ---- input ---- */
static WNDPROC g_pn_wndproc;
static HWND g_pn_wnd;
static int g_pn_unicode;

/* F10 is a Windows menu key: unhandled, it puts the window into a modal menu loop and the game stops drawing until the next key */
static LRESULT CALLBACK pn_wndproc(HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
    if ((msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) && wp == VK_F10)
        for (int k = 0; k < PN_K_COUNT; k++)
            if (menu_window_key(k) == VK_F10) return 0;
    return g_pn_unicode ? CallWindowProcW(g_pn_wndproc, w, msg, wp, lp) : CallWindowProcA(g_pn_wndproc, w, msg, wp, lp);
}

static void pn_guard_window(void)
{
    HWND w = testmode_find_window();
    if (!w || w == g_pn_wnd) return;
    g_pn_wnd = w;
    g_pn_unicode = IsWindowUnicode(w);
    g_pn_wndproc = (WNDPROC)(g_pn_unicode ? GetWindowLongW(w, GWL_WNDPROC) : GetWindowLongA(w, GWL_WNDPROC));
    if (g_pn_unicode) SetWindowLongW(w, GWL_WNDPROC, (LONG)pn_wndproc);
    else SetWindowLongA(w, GWL_WNDPROC, (LONG)pn_wndproc);
}

static int pn_key(int vk, int fg) { return vk && (inject_vk_down(vk) || (fg && (GetAsyncKeyState(vk) & 0x8000))); }

static unsigned pn_buttons(void)
{
    HWND w = testmode_find_window();
    int fg = w && GetForegroundWindow() == w;
    unsigned short pb = 0;
    short lx = 0, ly = 0;
    testmode_pad_snapshot(&pb, &lx, &ly);
    unsigned pad_open = menu_panel_pad(), down = 0;
    if (pn_key(menu_window_key(PN_K_ITEMS), fg) || (pad_open && (pb & pad_open) == pad_open)) down |= PN_B_TOGGLE;
    if (pn_key(menu_window_key(PN_K_HELP), fg)) down |= PN_B_HELP;
    if (pn_key(menu_window_key(PN_K_SKILLS), fg)) down |= PN_B_SKILLS;
    if (pn_key(menu_window_key(PN_K_DEBUG), fg)) down |= PN_B_DEBUG;
    if (pn_key(VK_UP, fg) || (pb & 0x0001) || ly > 22000) down |= PN_B_UP;
    if (pn_key(VK_DOWN, fg) || (pb & 0x0002) || ly < -22000) down |= PN_B_DOWN;
    if (pn_key(VK_LEFT, fg) || (pb & 0x0004) || lx < -22000) down |= PN_B_LEFT;
    if (pn_key(VK_RIGHT, fg) || (pb & 0x0008) || lx > 22000) down |= PN_B_RIGHT;
    if (pn_key(VK_RETURN, fg) || (pb & 0x1000)) down |= PN_B_OK;
    if (pn_key(VK_ESCAPE, fg) || pn_key(VK_BACK, fg) || (pb & 0x2000)) down |= PN_B_BACK;
    return down;
}

static int pn_window_rows(void)
{
    if (g_pn_in.open == PN_B_SKILLS) return SK_ROWS;
    if (g_pn_in.open == PN_B_DEBUG) return db_rows();
    return pn_page_rows(g_pn_menu.page);
}

/* help, skills and debug: a plain list in g_pn_menu.sel / top; the help's pages are in .page */
static void pn_list_input(unsigned edge)
{
    pn_menu_t *m = &g_pn_menu;
    if (edge & (PN_B_TOGGLE | PN_B_BACK)) { pn_input_close(&g_pn_in); return; }
    if (g_pn_in.open == PN_B_HELP) {
        if (edge & PN_B_LEFT) m->page = (m->page + HP_PAGES - 1) % HP_PAGES;
        if (edge & (PN_B_RIGHT | PN_B_OK)) m->page = (m->page + 1) % HP_PAGES;
        return;
    }
    int n = pn_window_rows();
    if (edge & PN_B_UP) m->sel = (m->sel + n - 1) % n;
    if (edge & PN_B_DOWN) m->sel = (m->sel + 1) % n;
    pn_menu_scroll(m);
    if (!(edge & PN_B_OK)) return;
    if (g_pn_in.open == PN_B_SKILLS) sk_select(m->sel);
    else db_select(m->sel);
}

static void pn_window_opened(void)
{
    memset(&g_pn_menu, 0, sizeof g_pn_menu);
    g_pn_status[0] = 0;
    g_sk_free = 0;
    g_pn_target = pn_initial_target(g_pn_kind, g_pn_slot, g_pn_n);
}

static void pn_help_view(pn_view *v)
{
    char key[PN_K_COUNT + 1][8];
    const char *names[PN_K_COUNT + 1];
    for (int k = 0; k < PN_K_COUNT; k++) pn_key_name(menu_window_key(k), key[k], sizeof key[k]), names[k] = key[k];
    menu_unstuck_name(key[PN_K_COUNT], sizeof key[PN_K_COUNT]);
    names[PN_K_COUNT] = key[PN_K_COUNT];
    snprintf(v->title, sizeof v->title, "Rev 2 Unified %s: ajuda", R2_VERSION);
    snprintf(v->target, sizeof v->target, "%s (página %d de %d)", hp_titles[g_pn_menu.page], g_pn_menu.page + 1, HP_PAGES);
    snprintf(v->hint, sizeof v->hint, "Esquerda/direita ou Enter: trocar de página  |  Esc ou %s: fechar  |  As teclas mudam no rev2_coop.ini", names[PN_K_HELP]);
    v->sel = -1;
    v->nrows = 0;
    while (v->nrows < PN_VISIBLE && hp_line(g_pn_menu.page, v->nrows, names, v->rows[v->nrows].label, sizeof v->rows[v->nrows].label)) v->nrows++;
}

static void pn_list_view(pn_view *v)
{
    int n = pn_window_rows(), top = g_pn_menu.top;
    v->nrows = n - top < PN_VISIBLE ? n - top : PN_VISIBLE;
    v->sel = g_pn_menu.sel - top, v->more_up = top > 0, v->more_down = top + v->nrows < n;
}

static void pn_publish(void)
{
    pn_view v;
    memset(&v, 0, sizeof v);
    if (g_pn_in.open == PN_B_HELP) pn_help_view(&v);
    else if (g_pn_in.open == PN_B_SKILLS) pn_list_view(&v), sk_view(&v, g_pn_menu.top);
    else if (g_pn_in.open == PN_B_DEBUG) pn_list_view(&v), db_view(&v, g_pn_menu.top);
    else if (g_pn_in.open) {
        unsigned chr = g_pn_n ? mg_char(g_pn_ctrl[g_pn_target]) : 0;
        char key[8];
        pn_key_name(menu_window_key(PN_K_ITEMS), key, sizeof key);
        snprintf(v.title, sizeof v.title, "Rev 2 Unified: painel");
        snprintf(v.target, sizeof v.target, "Alvo: %s", g_pn_n ? pn_char_name(chr) : "nenhum");
        snprintf(v.status, sizeof v.status, "%s", g_pn_status);
        snprintf(v.hint, sizeof v.hint, "Setas ou direcional: navegar  |  Esquerda/direita: alvo  |  Enter ou A: confirmar  |  Esc ou B: voltar  |  %s: fechar", key);
        int n = pn_page_rows(g_pn_menu.page), top = g_pn_menu.top;
        v.nrows = n - top < PN_VISIBLE ? n - top : PN_VISIBLE;
        v.sel = g_pn_menu.sel - top, v.more_up = top > 0, v.more_down = top + v.nrows < n;
        for (int i = 0; i < v.nrows; i++) {
            const pn_item *it = pn_page_item(g_pn_menu.page, top + i);
            snprintf(v.rows[i].label, sizeof v.rows[i].label, "%s", it ? it->name : pn_main_label(top + i));
            const char *value = "";
            if (it && it->kind == PN_AMMO) snprintf(v.rows[i].value, sizeof v.rows[i].value, "+%u", it->count);
            else if (!it) {
                int row = top + i;
                value = row == PN_ROW_TARGET ? pn_char_name(chr) : row == PN_ROW_GOD ? (g_pn_god ? "Ligada" : "Desligada") : row == PN_ROW_INF ? (g_pn_inf ? "Ligada" : "Desligada")
                      : row >= PN_ROW_AMMO && row <= PN_ROW_MAT ? ">" : "";
                snprintf(v.rows[i].value, sizeof v.rows[i].value, "%s", value);
            }
        }
    }
    AcquireSRWLockExclusive(&g_pn_lock);
    g_pn_shown = g_pn_in.open != 0;
    g_pn_view = v;
    ReleaseSRWLockExclusive(&g_pn_lock);
}

/* every game pass, session or not (coop_game_frame) */
static void pn_frame(void)
{
    if (!r2_text_decrypted() || r2_pass()) return;
    pn_guard_window();
    db_observe();
    int in_episode = game_in_episode();
    int ok = in_episode && pn_available(in_episode, pn_raid(), w_demo_running() || sc_playing(0xFFFFFFFFu));
    if (ok) pn_collect();
    else g_pn_n = 0;
    int may_open = PN_B_HELP | PN_B_DEBUG | (ok ? PN_W_GAME : 0);
    int was_open = g_pn_in.open;
    unsigned edge = pn_input_step(&g_pn_in, pn_buttons(), may_open, GetTickCount());
    if (g_pn_in.open && g_pn_in.open != was_open) pn_window_opened(), edge = 0;
    if (g_pn_in.open && !(g_pn_in.open & may_open)) pn_input_close(&g_pn_in);
    else if (edge && g_pn_in.open == PN_B_TOGGLE) {
        const pn_item *it = NULL;
        int action = pn_menu_step(&g_pn_menu, edge, &it);
        pn_action(action, it);
    } else if (edge && g_pn_in.open)
        pn_list_input(edge);
    testmode_swallow_input(pn_input_swallow(&g_pn_in));
    if (ok) pn_cheats(), pn_pending_step();
    else if (g_pn_pend.item) {
        r2_log(PN_LOG "%s dropped: the scene changed while its resource loaded", g_pn_pend.item->name);
        g_pn_pend.item = NULL, g_pn_status[0] = 0;
    }
    pn_publish();
}
