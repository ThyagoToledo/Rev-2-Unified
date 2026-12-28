/*
 * p2guns_weapons.h: static catalog of verified MT Framework weapon/reload .lmt
 * banks inside uWp*.arc and per-character pl2000WhA/WrA availability, backed by
 * docs/f1_arc_lmt_deepdive.md (read-only ARC v7 / LMT v67 inspection).
 *
 * Pure read-only metadata for F3 runtime integration; no unverified item IDs.
 *
 * Author: ThyagoToledo
 * License: MIT (aligned with revelations2-coop baseline)
 */
#ifndef P2GUNS_WEAPONS_H
#define P2GUNS_WEAPONS_H

#include <stddef.h>
#include <stdint.h>
#include "p2guns_logic.h"

/* Extra verified weapon banks outside P2G_WCLASS_HANDGUN..P2G_WCLASS_MAGNUM */
enum {
    P2GW_WCLASS_EXTRA_BOWGUN = -10,   /* uWp0710.arc: pl2000BgA / pl2000CbG */
    P2GW_WCLASS_EXTRA_LAUNCHER = -11  /* uWp1100.arc: pl2000RlA / pl2000CRl */
};

typedef struct {
    int wclass;                 /* P2G_WCLASS_* or P2GW_WCLASS_EXTRA_* */
    const char *arc_name;       /* Source archive in arc/DX9NEXT/ */
    const char *stand_lmt;      /* Primary pl2000* standing/reload bank */
    uint16_t stand_slots;
    uint16_t stand_pop;
    const char *crouch_lmt;     /* Secondary crouch bank, or NULL if absent */
    uint16_t crouch_slots;
    uint16_t crouch_pop;
    const char *wp_model_lmt;   /* Weapon-mesh animation bank, or NULL */
} p2gw_bank_t;

typedef struct {
    int character;              /* P2G_CHAR_* */
    int has_wha_wra;            /* 1 = pl2000WhA (25) & WrA (25) in char .arc */
    int needs_raid_override;    /* 1 = requires Raid WhA/WrA fallback/override */
    const char *own_arc;        /* Primary campaign character .arc */
    const char *own_aca_lmt;    /* Character-specific AcA bank */
    uint16_t own_aca_slots;
    uint16_t own_aca_pop;
} p2gw_char_banks_t;

/* Table wrapped in accessor to avoid -Wunused-const-variable in other TUs */
static inline const p2gw_bank_t *p2gw_table_internal(uint32_t *out_count)
{
    static const p2gw_bank_t catalog[] = {
        {P2G_WCLASS_HANDGUN,         "uWp0100.arc", "pl2000HgA", 202, 45, NULL,        0,   0, "wp0100HgM"},
        {P2G_WCLASS_SHOTGUN,         "uWp0200.arc", "pl2000SgA", 202, 50, "pl2000CSg", 202, 34, "wp0200SgM"},
        {P2G_WCLASS_SMG,             "uWp0300.arc", "pl2000MpA", 202, 49, "pl2000CMp", 170, 20, "wp0300MpM"},
        {P2G_WCLASS_RIFLE,           "uWp0400.arc", "pl2000ArA", 202, 50, "pl2000CAr", 202, 34, "wp0400ArM"},
        {P2G_WCLASS_SNIPER,          "uWp0500.arc", "pl2000RfA", 202, 51, "pl2000CRf", 202, 35, "wp0500RfM"},
        {P2G_WCLASS_MAGNUM,          "uWp0600.arc", "pl2000MgA", 202, 46, "pl2000CMa", 244, 31, "wp0600MgM"},
        {P2GW_WCLASS_EXTRA_BOWGUN,   "uWp0710.arc", "pl2000BgA", 202, 47, "pl2000CbG", 202, 31, "wp0710BgM"},
        {P2GW_WCLASS_EXTRA_LAUNCHER, "uWp1100.arc", "pl2000RlA", 202, 51, "pl2000CRl", 202, 35, NULL}
    };
    if (out_count) *out_count = (uint32_t)(sizeof(catalog) / sizeof(catalog[0]));
    return catalog;
}

static inline uint32_t p2gw_catalog_count(void)
{
    uint32_t n = 0;
    (void)p2gw_table_internal(&n);
    return n;
}

static inline const p2gw_bank_t *p2gw_catalog_at(uint32_t idx)
{
    uint32_t n = 0;
    const p2gw_bank_t *t = p2gw_table_internal(&n);
    return idx < n ? &t[idx] : NULL;
}

static inline const p2gw_bank_t *p2gw_lookup_by_wclass(int wclass)
{
    if (wclass == P2G_WCLASS_SUPPORT) return NULL;
    uint32_t n = 0;
    const p2gw_bank_t *t = p2gw_table_internal(&n);
    for (uint32_t i = 0; i < n; i++)
        if (t[i].wclass == wclass) return &t[i];
    return NULL;
}

/*
 * Character bank availability verified in docs/f1_arc_lmt_deepdive.md:
 * - Barry/Claire/Moira share identical pl2000WhA (25 pop) and pl2000WrA (25 pop).
 * - Natalia (uPl2400/2450/2490) omits WhA/WrA; all 20 Raid arcs include them.
 */
static inline const p2gw_char_banks_t *p2gw_char_bank_info(int character)
{
    static const p2gw_char_banks_t chars[] = {
        {P2G_CHAR_CLAIRE,  1, 0, "uPl2200.arc", "pl2200AcA", 240,  18},
        {P2G_CHAR_MOIRA,   1, 0, "uPl2300.arc", "pl2300AcA", 242,  30},
        {P2G_CHAR_BARRY,   1, 0, "uPl2100.arc", "pl2100AcA", 252,  28},
        {P2G_CHAR_NATALIA, 0, 1, "uPl2400.arc", "pl2400AcA", 248, 118}
    };
    for (uint32_t i = 0; i < (uint32_t)(sizeof(chars) / sizeof(chars[0])); i++)
        if (chars[i].character == character) return &chars[i];
    return NULL;
}

static inline int p2gw_char_has_wh_wr(int character)
{
    const p2gw_char_banks_t *c = p2gw_char_bank_info(character);
    return c ? c->has_wha_wra : 0;
}

/* Returns 1 if Raid WhA/WrA override is needed (Natalia), 0 if native, -1 invalid */
static inline int p2gw_char_needs_raid_override(int character)
{
    const p2gw_char_banks_t *c = p2gw_char_bank_info(character);
    return c ? c->needs_raid_override : -1;
}

/* Policy + verified uWp*.arc bank check; caller checks override for Natalia */
static inline int p2gw_can_use_campaign_bank(int mode, int character, int wclass)
{
    return p2gw_lookup_by_wclass(wclass) != NULL && p2g_can_equip_class(mode, character, wclass);
}

#endif /* P2GUNS_WEAPONS_H */
