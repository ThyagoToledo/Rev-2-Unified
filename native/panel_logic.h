/* panel_logic.h: the panels of the campaign, pure rules and the F10 menu model (panel.inc runs them; tests/test_panel.c, test_panels2.c).
 * -DPN_MODEL_BEFORE_<SLOTS|OWNED|NATALIA|P2GUNS|COOP|RAID|DEAD|REFILL|ARM|DRAIN|TARGET|SWITCH|KEYS> drop one rule each and must FAIL the tests. */
#ifndef PANEL_LOGIC_H
#define PANEL_LOGIC_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "moiraguns_logic.h"

#define PN_VK_DEFAULT 0x79           /* F10 */
#define PN_VK_HELP 0x75              /* F6 */
#define PN_VK_SHOT 0x76              /* F7 */
#define PN_VK_SKILLS 0x7A            /* F11 */
#define PN_VK_DEBUG 0x7B             /* F12 */
#define PN_PAD_DEFAULT 0x0042u       /* XInput left thumb + d-pad down */
#define PN_VISIBLE 14
#define PN_LOAD_TIMEOUT_MS 10000u
#define PN_BARRY 0x15u
#define PN_CLAIRE 0x16u
#define PN_MOIRA 0x17u
#define PN_NATALIA 0x18u

enum { PN_GUN, PN_THROW, PN_AMMO, PN_HERB, PN_MAT };

/* arc: nativePCNext\arc\DX9NEXT\uWp<arc>.arc, loaded before the item is given (0 = the item has no unit) */
typedef struct { uint16_t id, arc; uint8_t kind, count; const char *name; } pn_item;

/* ids and names: inventory.ivt (id -> name index) and m02_sys_common_02_ptB */
static const pn_item pn_items[] = {
    {0x105, 100, PN_GUN, 1, "Pistola MPM"}, {0x106, 110, PN_GUN, 1, "Pistola P10"}, {0x107, 120, PN_GUN, 1, "Samurai Edge"},
    {0x109, 150, PN_GUN, 1, "Pistola de tiro triplo"},
    {0x10C, 200, PN_GUN, 1, "Espingarda M147S"}, {0x10D, 210, PN_GUN, 1, "Espingarda TAP194"}, {0x10F, 230, PN_GUN, 1, "Espingarda Hidra"},
    {0x110, 240, PN_GUN, 1, "Espingarda Drake"},
    {0x115, 300, PN_GUN, 1, "Submetralhadora AB50"}, {0x116, 310, PN_GUN, 1, "Submetralhadora AF"}, {0x117, 320, PN_GUN, 1, "Máquina de escrever Chicago"},
    {0x118, 330, PN_GUN, 1, "Submetralhadora AB50G"},
    {0x11C, 400, PN_GUN, 1, "Fuzil tático AK-7"}, {0x11D, 410, PN_GUN, 1, "Fuzil tático NSR47"}, {0x11E, 430, PN_GUN, 1, "Fuzil tático Esbanjador"},
    {0x125, 500, PN_GUN, 1, "Fuzil M1891/30"}, {0x126, 510, PN_GUN, 1, "Fuzil SVD"}, {0x127, 530, PN_GUN, 1, "Fuzil antimaterial"},
    {0x128, 540, PN_GUN, 1, "Fuzil Muramasa"},
    {0x12C, 600, PN_GUN, 1, "Magnum modelo 329"}, {0x12D, 610, PN_GUN, 1, "Magnum 2005M"}, {0x12E, 620, PN_GUN, 1, "Magnum Python"},
    {0x12F, 630, PN_GUN, 1, "Magnum Anaconda"}, {0x130, 640, PN_GUN, 1, "Magnum Cavaleiro Solitário"},
    {0x136, 710, PN_GUN, 1, "Besta"}, {0x13A, 1100, PN_GUN, 1, "Lança-foguetes"}, {0x13B, 1120, PN_GUN, 1, "Lança-foguetes infinito"},
    {0x147, 950, PN_THROW, 1, "Garrafa explosiva"}, {0x146, 990, PN_THROW, 1, "Garrafa incendiária"}, {0x145, 960, PN_THROW, 1, "Garrafa de fumaça"},
    {0x149, 980, PN_THROW, 1, "Garrafa de distração"},
    {0x201, 0, PN_AMMO, 45, "Munição de pistola"}, {0x202, 0, PN_AMMO, 16, "Munição de espingarda"}, {0x20A, 0, PN_AMMO, 80, "Munição de submetralhadora"},
    {0x203, 0, PN_AMMO, 64, "Munição de fuzil tático"}, {0x204, 0, PN_AMMO, 10, "Munição de fuzil"}, {0x205, 0, PN_AMMO, 6, "Munição de Magnum"},
    {0x301, 0, PN_HERB, 1, "Erva verde"}, {0x303, 0, PN_HERB, 1, "Erva vermelha"}, {0x304, 0, PN_HERB, 1, "Torniquete"}, {0x305, 0, PN_HERB, 1, "Desinfetante"},
    {0x801, 0, PN_MAT, 1, "Garrafa vazia"}, {0x802, 0, PN_MAT, 1, "Pano"}, {0x803, 0, PN_MAT, 1, "Álcool"}, {0x804, 0, PN_MAT, 1, "Pólvora"},
    {0x800, 0, PN_MAT, 1, "Pólvora de fumaça"}, {0x805, 0, PN_MAT, 1, "Químico odoroso"},
};
#define PN_ITEMS ((int)(sizeof pn_items / sizeof pn_items[0]))

static inline uint32_t pn_item_key(unsigned id) { return 0x07000000u | (id << 8); }
static inline int pn_known_char(unsigned chr) { return chr >= PN_BARRY && chr <= PN_NATALIA; }
static inline const char *pn_char_name(unsigned chr)
{
    return chr == PN_CLAIRE ? "Claire" : chr == PN_MOIRA ? "Moira" : chr == PN_BARRY ? "Barry" : chr == PN_NATALIA ? "Natalia" : "?";
}
/* FUN_00991510: these go to the four weapon entries 20..23; with none free PutItem throws the selected gun away */
static inline int pn_uses_gun_slot(unsigned id) { return (id >= 0x105 && id <= 0x13F) || (id >= 0x16A && id <= 0x178) || id == 0x102; }
/* thunk FUN_0065BE10: these keep no round count */
static inline int pn_has_no_count(unsigned id) { return id == 0x102 || id == 0x136 || id == 0x13B || id == 0x158; }

enum { PN_OK, PN_R_RAID, PN_R_NO_TARGET, PN_R_DEAD, PN_R_CHAR, PN_R_P2GUNS, PN_R_OWNED, PN_R_SLOTS, PN_R_BACKUP, PN_R_FILE, PN_R_LOAD, PN_R_GAME, PN_R_BUSY, PN_R_COUNT };

static inline const char *pn_reason_text(int r)
{
    static const char *const t[PN_R_COUNT] = {
        "Feito", "Indisponível no modo Raid", "Sem personagem alvo", "O personagem está caído", "Este personagem não usa este item",
        "As armas dos secundários estão desligadas (menu de pausa ou sala do co-op)", "O alvo já tem esta arma", "Os 4 espaços de arma estão cheios",
        "Recusado: a cópia de segurança do save falhou", "Arquivo da arma não encontrado na instalação", "O recurso da arma não carregou",
        "O jogo recusou (espaço ou pilha cheia)", "Aguarde o item anterior carregar",
    };
    return r >= 0 && r < PN_R_COUNT ? t[r] : "?";
}

static inline int pn_refuse(const pn_item *it, unsigned chr, int p2_guns, int owned, int free_gun_slots)
{
    if (!pn_known_char(chr)) return PN_R_NO_TARGET;
#ifndef PN_MODEL_BEFORE_NATALIA
    if (chr == PN_NATALIA && (it->kind == PN_GUN || it->kind == PN_THROW || it->kind == PN_AMMO)) return PN_R_CHAR;
#endif
#ifndef PN_MODEL_BEFORE_P2GUNS
    if (chr == PN_MOIRA && (it->kind == PN_GUN || it->kind == PN_AMMO) && !p2_guns) return PN_R_P2GUNS;
    if (chr == PN_MOIRA && it->kind == PN_GUN && !mg_category(it->id)) return PN_R_CHAR;
#else
    (void)p2_guns;
#endif
    if (it->kind != PN_GUN) return PN_OK;
#ifndef PN_MODEL_BEFORE_OWNED
    if (owned) return PN_R_OWNED;
#else
    (void)owned;
#endif
#ifndef PN_MODEL_BEFORE_SLOTS
    if (pn_uses_gun_slot(it->id) && free_gun_slots <= 0) return PN_R_SLOTS;
#else
    (void)free_gun_slots;
#endif
    return PN_OK;
}

/* the characters this PC may change: in co-op only its own, offline everyone but a partner's puppet (+0x7920 = 2) */
static inline int pn_targets(const unsigned chr[2], const unsigned kind[2], int online, int my_slot, int out[2])
{
    int n = 0;
    for (int s = 0; s < 2; s++) {
        if (!pn_known_char(chr[s]) || (kind[s] & 0xFF) == 2) continue;
#ifndef PN_MODEL_BEFORE_COOP
        if (online && (s != my_slot || (kind[s] & 0xFF) != 0)) continue;
#else
        (void)online, (void)my_slot;
#endif
        out[n++] = s;
    }
    return n;
}

/* the panel opens on the character the human of this PC controls (player+0x7920 == 0), not on slot 0 */
static inline int pn_initial_target(const unsigned kind[2], const int *list, int n)
{
#ifndef PN_MODEL_BEFORE_TARGET
    for (int i = 0; i < n; i++)
        if ((kind[list[i]] & 0xFF) == 0) return i;
#else
    (void)kind, (void)list, (void)n;
#endif
    return 0;
}

static inline void pn_given_text(char *out, size_t size, const char *item, const char *who) { snprintf(out, size, "%s: entregue para %s", item, who); }

static inline int pn_available(int in_episode, int raid, int scene)
{
#ifdef PN_MODEL_BEFORE_RAID
    (void)raid;
    return in_episode && !scene;
#else
    return in_episode && !raid && !scene;
#endif
}

/* 0x79..0x7D: the engine's dying / rescue chain, its hp is not ours to touch */
static inline int pn_alive(int hp, unsigned action)
{
#ifdef PN_MODEL_BEFORE_DEAD
    (void)hp, (void)action;
    return 1;
#else
    return hp > 0 && (action < 0x79u || action > 0x7Du);
#endif
}
static inline int pn_heal_value(int hp, int max, unsigned action) { return pn_alive(hp, action) && max > 0 && hp < max ? max : -1; }

/* new round count of an inventory entry (guns: the loaded rounds; ammo: the stack), -1 = leave it */
static inline int pn_refill_value(unsigned id, int count, int max)
{
    int counted = (id >> 8) == 2 || (pn_uses_gun_slot(id) && !pn_has_no_count(id));
#ifdef PN_MODEL_BEFORE_REFILL
    counted = id != 0;
#endif
    return counted && max > 0 && max <= 999 && count >= 0 && count < max ? max : -1;
}

/* ---- settings: rev2_coop.ini help_key, shot_key, panel_key, skills_key, debug_key = F1..F12 (not F8 / F9) | a letter or digit | off;
 * panel_pad = a hex mask of XInput buttons | 0 ---- */
static inline int pn_key_parse(const char *s, int def)
{
    if (!s || !s[0]) return def;
    if (!strcmp(s, "0") || !strcmp(s, "off") || !strcmp(s, "OFF")) return 0;
    char c = s[0] >= 'a' && s[0] <= 'z' ? (char)(s[0] - 32) : s[0];
    if (c == 'F' && s[1]) {
        int n = atoi(s + 1);
        if (n < 1 || n > 12 || n == 8 || n == 9) return def;   /* F8 frees a stuck character, F9 Moira's guns */
        return 0x70 + n - 1;
    }
    return !s[1] && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) ? c : def;
}

/* one key, one function: a key already taken (an earlier entry, F8, F9, the unstuck key) falls back to the entry's default, else off */
enum { PN_K_ITEMS, PN_K_HELP, PN_K_SHOT, PN_K_SKILLS, PN_K_DEBUG, PN_K_COUNT };
static const int pn_key_defaults[PN_K_COUNT] = {PN_VK_DEFAULT, PN_VK_HELP, PN_VK_SHOT, PN_VK_SKILLS, PN_VK_DEBUG};
static inline int pn_key_taken(const int *vk, int n, int key, int unstuck)
{
    if (key == 0x77 || key == 0x78 || (unstuck && key == unstuck)) return 1;
    for (int i = 0; i < n; i++)
        if (vk[i] == key) return 1;
    return 0;
}
static inline void pn_keys_resolve(int vk[PN_K_COUNT], int unstuck)
{
#ifdef PN_MODEL_BEFORE_KEYS
    (void)vk, (void)unstuck;
#else
    for (int i = 0; i < PN_K_COUNT; i++) {
        if (!vk[i] || !pn_key_taken(vk, i, vk[i], unstuck)) continue;
        vk[i] = pn_key_taken(vk, i, pn_key_defaults[i], unstuck) ? 0 : pn_key_defaults[i];
    }
#endif
}
static inline void pn_key_name(int vk, char *out, size_t size)
{
    if (vk >= 0x70 && vk <= 0x7B) snprintf(out, size, "F%d", vk - 0x70 + 1);
    else if (vk) snprintf(out, size, "%c", vk);
    else snprintf(out, size, "off");
}
static inline unsigned pn_pad_parse(const char *s)
{
    char *end = NULL;
    if (!s || !s[0]) return PN_PAD_DEFAULT;
    unsigned long v = strtoul(s, &end, 0);
    return end == s || v > 0xFFFFu ? PN_PAD_DEFAULT : (unsigned)v;
}

/* ---- input: open / close / switch and navigation from one button mask a pass ----
 * one bit per window key (TOGGLE = the F10 items panel); in->open is the bit of the window on screen, 0 = none */
enum { PN_B_TOGGLE = 1, PN_B_UP = 2, PN_B_DOWN = 4, PN_B_LEFT = 8, PN_B_RIGHT = 16, PN_B_OK = 32, PN_B_BACK = 64, PN_B_HELP = 128, PN_B_SKILLS = 256, PN_B_DEBUG = 512, PN_B_SWITCH = 1024 };
#define PN_B_WINDOWS (PN_B_TOGGLE | PN_B_HELP | PN_B_SKILLS | PN_B_DEBUG)
#define PN_W_GAME (PN_B_TOGGLE | PN_B_SKILLS)   /* change the game: campaign play only, never Raid, cutscenes or menus */
#define PN_B_REPEAT (PN_B_UP | PN_B_DOWN | PN_B_LEFT | PN_B_RIGHT)

typedef struct { int open, armed, draining; unsigned prev; uint32_t next; } pn_input_t;

/* the pressed edges of this pass (moves repeat). may_open = the window bits allowed now. The open window's own key comes back as TOGGLE (close),
 * another allowed window's key switches to it (SWITCH); nothing else is heard until the opening keys are up */
static inline unsigned pn_input_step(pn_input_t *in, unsigned down, int may_open, uint32_t now)
{
    unsigned edge = down & ~in->prev;
    if (edge & PN_B_REPEAT) in->next = now + 420;
    else if ((down & PN_B_REPEAT) && (int32_t)(now - in->next) >= 0) edge |= down & PN_B_REPEAT, in->next = now + 90;
    in->prev = down;
    if (in->draining && !down) in->draining = 0;
    if (!in->open) {
        unsigned want = edge & (unsigned)may_open & PN_B_WINDOWS;
        if (want) in->open = (int)(want & (0u - want)), in->armed = 0;
        return 0;
    }
#ifndef PN_MODEL_BEFORE_ARM
    if (!in->armed) {
        if (!down) in->armed = 1;
        return 0;
    }
#endif
    unsigned other = edge & PN_B_WINDOWS & ~(unsigned)in->open;
    edge &= ~other;
#ifndef PN_MODEL_BEFORE_SWITCH
    other &= (unsigned)may_open;
    if (other) {
        in->open = (int)(other & (0u - other)), in->armed = 0;
        return PN_B_SWITCH;
    }
#endif
    if (edge & (unsigned)in->open) edge = (edge & ~(unsigned)in->open) | PN_B_TOGGLE;
    return edge;
}
static inline void pn_input_close(pn_input_t *in)
{
    in->open = 0;
#ifndef PN_MODEL_BEFORE_DRAIN
    in->draining = 1;
#endif
}
/* the game gets no input while this says 1 */
static inline int pn_input_swallow(const pn_input_t *in) { return in->open || in->draining; }

/* ---- the menu ---- */
enum { PN_PAGE_MAIN, PN_PAGE_GUN, PN_PAGE_THROW, PN_PAGE_AMMO, PN_PAGE_HERB, PN_PAGE_MAT };
enum { PN_ROW_TARGET, PN_ROW_GOD, PN_ROW_INF, PN_ROW_HEAL, PN_ROW_FILL, PN_ROW_AMMO, PN_ROW_GUN, PN_ROW_THROW, PN_ROW_HERB, PN_ROW_MAT, PN_ROW_CLOSE, PN_MAIN_ROWS };
enum { PN_A_NONE, PN_A_CLOSE, PN_A_TARGET_PREV, PN_A_TARGET_NEXT, PN_A_GOD, PN_A_INF, PN_A_HEAL, PN_A_FILL, PN_A_GIVE };

typedef struct { int page, sel, top, main_sel; } pn_menu_t;

static inline int pn_page_kind(int page)
{
    return page == PN_PAGE_GUN ? PN_GUN : page == PN_PAGE_THROW ? PN_THROW : page == PN_PAGE_AMMO ? PN_AMMO : page == PN_PAGE_HERB ? PN_HERB : PN_MAT;
}
static inline const pn_item *pn_page_item(int page, int row)
{
    for (int i = 0; page != PN_PAGE_MAIN && i < PN_ITEMS; i++)
        if (pn_items[i].kind == pn_page_kind(page) && row-- == 0) return &pn_items[i];
    return NULL;
}
static inline int pn_page_rows(int page)
{
    if (page == PN_PAGE_MAIN) return PN_MAIN_ROWS;
    int n = 0;
    while (pn_page_item(page, n)) n++;
    return n;
}
static inline const char *pn_main_label(int row)
{
    static const char *const t[PN_MAIN_ROWS] = {"Alvo", "Imortalidade", "Munição infinita", "Curar o alvo", "Encher a munição agora", "Dar munição", "Dar arma", "Dar arremessável",
                                                "Ervas e remédios", "Materiais de criação", "Fechar"};
    return row >= 0 && row < PN_MAIN_ROWS ? t[row] : "";
}

static inline void pn_menu_scroll(pn_menu_t *m)
{
    if (m->sel < m->top) m->top = m->sel;
    if (m->sel >= m->top + PN_VISIBLE) m->top = m->sel - PN_VISIBLE + 1;
}

/* one input pass on the menu; *item = what PN_A_GIVE gives */
static inline int pn_menu_step(pn_menu_t *m, unsigned edge, const pn_item **item)
{
    static const int sub[PN_MAIN_ROWS] = {0, 0, 0, 0, 0, PN_PAGE_AMMO, PN_PAGE_GUN, PN_PAGE_THROW, PN_PAGE_HERB, PN_PAGE_MAT, 0};
    *item = NULL;
    if (edge & PN_B_TOGGLE) return PN_A_CLOSE;
    if (edge & PN_B_BACK) {
        if (m->page == PN_PAGE_MAIN) return PN_A_CLOSE;
        m->page = PN_PAGE_MAIN, m->sel = m->main_sel, m->top = 0;
        return PN_A_NONE;
    }
    int n = pn_page_rows(m->page);
    if (edge & PN_B_UP) m->sel = (m->sel + n - 1) % n;
    if (edge & PN_B_DOWN) m->sel = (m->sel + 1) % n;
    pn_menu_scroll(m);
    if (edge & PN_B_LEFT) return PN_A_TARGET_PREV;
    if (edge & PN_B_RIGHT) return PN_A_TARGET_NEXT;
    if (!(edge & PN_B_OK)) return PN_A_NONE;
    if (m->page != PN_PAGE_MAIN) {
        *item = pn_page_item(m->page, m->sel);
        return PN_A_GIVE;
    }
    if (sub[m->sel]) {
        m->main_sel = m->sel, m->page = sub[m->sel], m->sel = 0, m->top = 0;
        return PN_A_NONE;
    }
    return m->sel == PN_ROW_TARGET ? PN_A_TARGET_NEXT : m->sel == PN_ROW_GOD ? PN_A_GOD : m->sel == PN_ROW_INF ? PN_A_INF : m->sel == PN_ROW_HEAL ? PN_A_HEAL
         : m->sel == PN_ROW_FILL ? PN_A_FILL : PN_A_CLOSE;
}

/* what overlay.c draws; filled on the game thread (panel.inc), read on the Present thread through pn_view_get */
typedef struct pn_view {
    char title[64], target[64], status[160], hint[256];
    int nrows, sel, more_up, more_down;
    struct { char label[96], value[48]; } rows[PN_VISIBLE];
} pn_view;
int pn_view_get(pn_view *out);

#endif
