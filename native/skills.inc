/* skills.inc: the F11 panel of the campaign skill tree (rules: skill_logic.h). Reads and writes go through the game's own accessors of the story block
 * (ecx = block + 0x20), as its skill screen does (0x95CCB0 reads, 0x95D470 writes, 0x89CBF0 spends BP). Included by panel.inc. */
#include "skill_logic.h"

#define SK_LOG "skills: "
#define SK_BLOCK 0x157D120u
#define SK_PARAMS 0x157AE50u         /* +0x2C: the skill table of the campaign (prices) */
#define SK_OWNED_FN 0x97D630u
#define SK_LEVEL_FN 0x97CCD0u
#define SK_ON_FN 0x97D600u
#define SK_SET_OWNED_FN 0x97E7D0u
#define SK_SET_LEVEL_FN 0x97E7A0u
#define SK_ENABLE_FN 0x97E110u
#define SK_DISABLE_FN 0x97E080u
#define SK_SPEND_FN 0x89CBF0u
#define SK_PRICE_FN 0xA33C60u

static int g_sk_free;   /* off again at every opening */

static int sk_game_ok(void)
{
    static const struct { unsigned at; unsigned char b[8]; } want[] = {
        {SK_OWNED_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_LEVEL_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_ON_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_SET_OWNED_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_SET_LEVEL_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_ENABLE_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_DISABLE_FN, {0x56, 0xFF, 0x74, 0x24, 0x08, 0x8B, 0xF1, 0xE8}},
        {SK_SPEND_FN, {0x56, 0x8B, 0xF1, 0x80, 0x7E, 0x1C, 0x00, 0x75}},
        {SK_PRICE_FN, {0x51, 0x56, 0x8B, 0xF1, 0xC7, 0x44, 0x24, 0x04}},
    };
    for (unsigned i = 0; i < sizeof want / sizeof want[0]; i++) {
        unsigned char cur[8] = {0};
        if (!r2_safe_read((void *)want[i].at, cur, sizeof cur) || memcmp(cur, want[i].b, sizeof cur)) return 0;
    }
    /* the game's tree must be the one the rules were written from */
    static const struct { unsigned at; int rows; } table[2] = {{0x14E9AD0u, 15}, {0x14E9C38u, 12}};
    int found = 0;
    for (int t = 0; t < 2; t++)
        for (int r = 0; r < table[t].rows; r++) {
            struct { int id, extra, row, col; unsigned char req[8]; } e;
            if (!r2_safe_read((void *)(table[t].at + 0x18u * (unsigned)r), &e, sizeof e)) return 0;
            unsigned req = 0;
            for (int c = 0; c < 7; c++) req |= e.req[c] ? SK_C(c) : 0;
            for (int i = 0; i < SK_COUNT; i++)
                found += sk_defs[i].id == e.id && sk_defs[i].table == t && sk_defs[i].extra == e.extra && sk_defs[i].row == e.row && sk_defs[i].col == e.col && sk_defs[i].req == req;
        }
    return found == SK_COUNT;
}

static int sk_ready(void) { return rd32(SK_BLOCK) && rd32(SK_PARAMS) && sk_game_ok(); }
static unsigned sk_bp(void) { return rd32(rd32(SK_BLOCK) + 0xE88); }

static unsigned sk_ask(unsigned fn, unsigned id)
{
    unsigned a[2] = {rd32(SK_BLOCK) + 0x20, id};
    return do_call(2, fn, a, 2);
}

static void sk_read(sk_state st[SK_COUNT])
{
    for (int i = 0; i < SK_COUNT; i++) {
        unsigned id = sk_defs[i].id;
        st[i].owned = (sk_ask(SK_OWNED_FN, id) & 0xFF) != 0;
        st[i].level = (int)sk_ask(SK_LEVEL_FN, id);
        st[i].on = (sk_ask(SK_ON_FN, id) & 0xFF) != 0;
    }
}

static unsigned sk_price(unsigned price_id)
{
    unsigned a[3] = {rd32(SK_PARAMS) + 0x2C, price_id, 5};
    return do_call(2, SK_PRICE_FN, a, 3);
}

/* the game's lock around the story block, taken on its own condition (0x95D470) */
static CRITICAL_SECTION *sk_lock(void)
{
    unsigned s = rd32(SK_BLOCK);
    unsigned char a = 0, b = 0;
    r2_safe_read((void *)(s + 0x1C), &a, 1);
    r2_safe_read((void *)0x15DE644, &b, 1);
    if (!a && !b) return NULL;
    CRITICAL_SECTION *cs = (CRITICAL_SECTION *)(s + 4);
    EnterCriticalSection(cs);
    return cs;
}
static void sk_unlock(CRITICAL_SECTION *cs) { if (cs) LeaveCriticalSection(cs); }

static void sk_write(int i, sk_state v)
{
    unsigned obj = rd32(SK_BLOCK) + 0x20, id = sk_defs[i].id;
    unsigned owned[3] = {obj, id, v.owned}, level[3] = {obj, id, (unsigned)v.level}, on[2] = {obj, id};
    CRITICAL_SECTION *cs = sk_lock();
    do_call(2, SK_SET_OWNED_FN, owned, 3);
    do_call(2, SK_SET_LEVEL_FN, level, 3);
    do_call(2, v.on ? SK_ENABLE_FN : SK_DISABLE_FN, on, 2);
    sk_unlock(cs);
}

static void sk_buy(int i)
{
    static const char *const why[] = {"", "já está completa", "falta a habilidade da linha de cima", "falta BP", "o jogo não informou o preço"};
    sk_state st[SK_COUNT];
    sk_read(st);
    unsigned bp = sk_bp(), price = sk_price(sk_price_id(i, st));
    int r = sk_check(i, st, bp, price, g_sk_free);
    if (r != SK_OK) {
        snprintf(g_pn_status, sizeof g_pn_status, "%s: %s", sk_defs[i].name, why[r]);
        return;
    }
    if (!pn_may_write_inventory()) { pn_say(sk_defs[i].name, PN_R_BACKUP); return; }
    if (!g_sk_free) {
        unsigned a[2] = {rd32(SK_BLOCK), price};
        do_call(2, SK_SPEND_FN, a, 2);
    }
    sk_state v = sk_after_buy(i, st);
    sk_write(i, v);
    int ok = (sk_ask(SK_OWNED_FN, sk_defs[i].id) & 0xFF) && (int)sk_ask(SK_LEVEL_FN, sk_defs[i].id) == v.level;
    snprintf(g_pn_status, sizeof g_pn_status, ok ? "%s: nível %d" : "%s: o jogo não gravou o nível %d", sk_defs[i].name, v.level + 1);
    r2_log(SK_LOG "%s (%04x) level %d, BP %u -> %u%s%s", sk_defs[i].name, sk_defs[i].id, v.level + 1, bp, sk_bp(), g_sk_free ? " (free)" : "", ok ? "" : ", write failed");
    r2_event("Habilidade %s nível %d, BP %u -> %u", sk_defs[i].name, v.level + 1, bp, sk_bp());
}

static void sk_select(int row)
{
    if (!sk_ready()) { snprintf(g_pn_status, sizeof g_pn_status, "Habilidades indisponíveis nesta versão do jogo"); return; }
    if (row == SK_ROW_FREE) {
        g_sk_free = !g_sk_free;
        r2_event("Compra grátis %s", g_sk_free ? "ligada" : "desligada");
    } else if (row == SK_ROW_ADD_BP) {
        if (!pn_may_write_inventory()) { pn_say("Somar BP", PN_R_BACKUP); return; }
        CRITICAL_SECTION *cs = sk_lock();
        unsigned bp = sk_bp(), now = sk_bp_add(bp);
        wr(rd32(SK_BLOCK) + 0xE88, &now, 4);
        sk_unlock(cs);
        snprintf(g_pn_status, sizeof g_pn_status, "BP: %u", sk_bp());
        r2_event("BP somado: %u -> %u", bp, sk_bp());
    } else if (row == SK_ROW_ALL) {
        if (!pn_may_write_inventory()) { pn_say("Liberar todas", PN_R_BACKUP); return; }
        for (int i = 0; i < SK_COUNT; i++) sk_write(i, sk_at_max(i));
        snprintf(g_pn_status, sizeof g_pn_status, "Todas as habilidades no nível máximo");
        r2_event("Habilidades: todas liberadas");
    } else
        sk_buy(row - SK_ROW_FIRST);
}

static void sk_view(pn_view *v, int top)
{
    snprintf(v->title, sizeof v->title, "Rev 2 Unified: habilidades");
    snprintf(v->hint, sizeof v->hint, "Enter: comprar  |  Esc: fechar  |  Vale para o save deste PC, gravado no próximo salvamento do jogo. "
             "Algum efeito pode só valer após recarregar a fase (não confirmado).");
    if (!sk_ready()) {
        snprintf(v->target, sizeof v->target, "Indisponível nesta versão do jogo");
        return;
    }
    sk_state st[SK_COUNT];
    sk_read(st);
    unsigned bp = sk_bp();
    snprintf(v->target, sizeof v->target, "BP: %u", bp);
    for (int k = 0; k < v->nrows; k++) {
        int row = top + k;
        if (row == SK_ROW_FREE) snprintf(v->rows[k].label, sizeof v->rows[k].label, "Compra grátis"), snprintf(v->rows[k].value, sizeof v->rows[k].value, "%s", g_sk_free ? "Ligada" : "Desligada");
        else if (row == SK_ROW_ADD_BP) snprintf(v->rows[k].label, sizeof v->rows[k].label, "Somar 10.000 BP");
        else if (row == SK_ROW_ALL) snprintf(v->rows[k].label, sizeof v->rows[k].label, "Liberar todas");
        else {
            int i = row - SK_ROW_FIRST;
            snprintf(v->rows[k].label, sizeof v->rows[k].label, "%s", sk_defs[i].name);
            sk_value_text(v->rows[k].value, sizeof v->rows[k].value, i, st, bp, sk_price(sk_price_id(i, st)), g_sk_free);
        }
    }
}
