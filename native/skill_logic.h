/* skill_logic.h: the campaign skill tree as pure rules (skills.inc runs them; tests/test_panels2.c).
 * -DSK_MODEL_BEFORE_<REQ|PRICE|MAX|FREE> drop one rule each and must FAIL the tests. */
#ifndef SKILL_LOGIC_H
#define SKILL_LOGIC_H

#include <stdint.h>
#include <stdio.h>

#define SK_COUNT 27
#define SK_BP_GRANT 10000u
#define SK_BP_MAX 9999999u

/* the game's two tables (0x14E9AD0, 0x14E9C38): extra = levels above the first, req = columns of the row above that must be owned (bit n = column n).
 * names: PlayerSkillCampaignTable column 3 (id -> message) into message\win\m37_sys_skill_ptB */
typedef struct { uint16_t id; uint8_t extra, table, row, col, req; const char *name; } sk_def;
#define SK_C(n) (1u << (n))
static const sk_def sk_defs[SK_COUNT] = {
    {0x4100, 2, 0, 0, 2, 0, "Arremessador"},
    {0x1600, 2, 0, 0, 4, 0, "Cura rápida"},
    {0x1000, 2, 0, 0, 6, 0, "Energia ao agachar"},
    {0x1200, 2, 0, 1, 2, SK_C(2), "Fugir"},
    {0x1700, 2, 0, 1, 4, SK_C(4), "Conhecimento médico"},
    {0x4200, 2, 0, 1, 6, SK_C(6), "Faca de arremetida"},
    {0x0900, 2, 0, 2, 2, SK_C(2), "Vantagem ao agachar"},
    {0x0100, 2, 0, 2, 4, SK_C(4), "Ataque de investida"},
    {0x0300, 2, 0, 2, 6, SK_C(6), "Sequência"},
    {0x1300, 2, 0, 3, 2, SK_C(2), "Extensão de fuga"},
    {0x0400, 2, 0, 3, 4, SK_C(4), "Ataque surpresa"},
    {0x2200, 2, 0, 3, 6, SK_C(6), "Faca rápida"},
    {0x1400, 2, 0, 4, 3, SK_C(2) | SK_C(4), "Recuperação de fuga"},
    {0x2400, 0, 0, 4, 5, SK_C(4) | SK_C(6), "Dor aguda"},
    {0x1500, 0, 0, 5, 4, SK_C(3) | SK_C(5), "Cancelamento de fuga"},
    {0x3600, 2, 1, 0, 0, 0, "Mudança"},
    {0x2500, 2, 1, 0, 2, 0, "Demolir"},
    {0x4300, 2, 1, 0, 4, 0, "Assentar tijolos"},
    {0x3300, 0, 1, 0, 6, 0, "Resgate ágil"},
    {0x3200, 0, 1, 1, 0, SK_C(0), "Sacada"},
    {0x4400, 2, 1, 1, 2, SK_C(2), "Luz é poder"},
    {0x3800, 2, 1, 1, 4, SK_C(4), "Sexto sentido"},
    {0x3400, 0, 1, 1, 6, SK_C(6), "Jogada dupla"},
    {0x2000, 2, 1, 2, 0, SK_C(0), "Último sobrevivente"},
    {0x4500, 0, 1, 2, 2, SK_C(2), "Combatente do pé de cabra"},
    {0x4600, 0, 1, 2, 4, SK_C(4), "Combatente do tijolo"},
    {0x4700, 0, 1, 2, 6, SK_C(6), "Cura de longo alcance"},
};

typedef struct { int level; uint8_t owned, on; } sk_state;   /* level 0 = the first one, only meaningful when owned */
enum { SK_OK, SK_R_COMPLETE, SK_R_LOCKED, SK_R_BP, SK_R_PRICE };

static inline int sk_max(int i) { return sk_defs[i].extra + 1; }
static inline int sk_level(int i, const sk_state *st) { return st[i].owned ? st[i].level + 1 : 0; }
static inline int sk_complete(int i, const sk_state *st)
{
#ifdef SK_MODEL_BEFORE_MAX
    (void)i, (void)st;
    return 0;
#else
    return st[i].owned && st[i].level >= sk_defs[i].extra;
#endif
}
static inline int sk_unlocked(int i, const sk_state *st)
{
#ifndef SK_MODEL_BEFORE_REQ
    for (int col = 0; col < 7; col++) {
        if (!(sk_defs[i].req & SK_C(col))) continue;
        int have = 0;
        for (int j = 0; j < SK_COUNT; j++)
            if (sk_defs[j].table == sk_defs[i].table && sk_defs[j].row + 1 == sk_defs[i].row && sk_defs[j].col == col) have = st[j].owned;
        if (!have) return 0;
    }
#else
    (void)i, (void)st;
#endif
    return 1;
}
/* the game keys a level's price by id + level number (FUN_0095d2c0) */
static inline unsigned sk_price_id(int i, const sk_state *st)
{
#ifdef SK_MODEL_BEFORE_PRICE
    return sk_defs[i].id + (st[i].owned ? (unsigned)st[i].level : 0u);
#else
    return sk_defs[i].id + (st[i].owned ? (unsigned)st[i].level + 1u : 0u);
#endif
}
/* price 0 = the game's table gave none: never taken as free */
static inline int sk_check(int i, const sk_state *st, unsigned bp, unsigned price, int free_mode)
{
    if (sk_complete(i, st)) return SK_R_COMPLETE;
    if (!sk_unlocked(i, st)) return SK_R_LOCKED;
#ifndef SK_MODEL_BEFORE_FREE
    if (free_mode) return SK_OK;
#else
    (void)free_mode;
#endif
    if (!price) return SK_R_PRICE;
    return bp >= price ? SK_OK : SK_R_BP;
}
static inline sk_state sk_after_buy(int i, const sk_state *st)
{
    sk_state s = {st[i].owned ? st[i].level + 1 : 0, 1, 1};
    return s;
}
static inline sk_state sk_at_max(int i)
{
    sk_state s = {sk_defs[i].extra, 1, 1};
    return s;
}
static inline unsigned sk_bp_add(unsigned bp) { return bp >= SK_BP_MAX - SK_BP_GRANT ? (bp > SK_BP_MAX ? bp : SK_BP_MAX) : bp + SK_BP_GRANT; }

static inline void sk_value_text(char *out, size_t size, int i, const sk_state *st, unsigned bp, unsigned price, int free_mode)
{
    int r = sk_check(i, st, bp, price, free_mode), lv = sk_level(i, st), max = sk_max(i);
    if (r == SK_R_COMPLETE) snprintf(out, size, "%d/%d  completa", lv, max);
    else if (r == SK_R_PRICE) snprintf(out, size, "%d/%d  sem preço", lv, max);
    else snprintf(out, size, "%d/%d  %u BP  %s", lv, max, price, r == SK_R_LOCKED ? "falta requisito" : r == SK_R_BP ? "falta BP" : free_mode ? "grátis" : "comprar");
}

enum { SK_ROW_FREE, SK_ROW_ADD_BP, SK_ROW_ALL, SK_ROW_FIRST };
#define SK_ROWS (SK_ROW_FIRST + SK_COUNT)

#endif
