/*
 * p2guns_hooks.inc: Wave 4 safe F3/F4 live-hook layer for Rev2CoopPlus.
 *
 * Strictly default OFF at boot (mode=0, loot=0, ammo=100%, hp=100%,
 * bench_hook=0, dry_run=1). Zero game memory is patched automatically.
 *
 * F3: weapon-bank override planner consuming verified p2guns_weapons.h data.
 * F4: safe bench-hook anchor descriptor at 0x7FF919 (NEVER 0x7FF910, which
 *     contains an un-relocated E8 rel32 call at offset +4), verified against
 *     exact bytes 8b 43 0c 33 ff 85 c0, plus int64_t-safe scaling preview.
 *
 * Author: ThyagoToledo
 */
#ifndef P2GUNS_HOOKS_INC_INCLUDED
#define P2GUNS_HOOKS_INC_INCLUDED

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "p2guns_logic.h"
#include "p2guns_weapons.h"

/* Verified anchor inside cSmRemodelTableAction::Start (f1_runtime_probe) */
#define P2G_F4_BENCH_ANCHOR     0x007FF919u
#define P2G_F4_UNSAFE_PROLOGUE  0x007FF910u
#define P2G_F4_ANCHOR_LEN       7u
#define P2G_SCALE_MAX_ITEMS     1000000

/* F3 planner states */
enum {
    P2G_F3_IDLE = 0,          /* Vanilla / mode OFF */
    P2G_F3_PLANNED = 1,       /* Native bank available (Moira/Claire/Barry) */
    P2G_F3_NEEDS_RAID = 2     /* Natalia: requires Raid WhA/WrA override */
};

typedef struct {
    int state;                /* P2G_F3_* */
    int char_id;              /* P2G_CHAR_* (default Moira for P2 preview) */
    int wclass;               /* P2G_WCLASS_* */
    int needs_raid_override;  /* 1 for Natalia, 0 otherwise */
    int slot4_preserved;      /* Always 1 for support chars */
    const char *bank_arc;     /* e.g. "uWp0100.arc" or "none" */
    const char *bank_lmt;     /* e.g. "pl2000HgA" or "none" */
} p2g_f3_state_t;

typedef struct {
    int bench_hook;           /* 0 = disarmed (default), 1 = dry-run armed */
    int dry_run;              /* Always 1 until live trampoline approved */
    int sig_ok;               /* 1 after exact 0x7FF919 byte check passed */
    uint32_t sig_mismatch;    /* Count of failed arm attempts */
    uint32_t anchor_addr;     /* Always P2G_F4_BENCH_ANCHOR */
    int last_arm_rc;          /* 1 = ok, 0 = rejected */
} p2g_f4_state_t;

typedef struct {
    int base_count;
    int ammo_scaled;
    int hp_scaled;
    int stack_limit;
} p2g_f4_scale_t;

/* Extended console subcommands handled alongside p2g_parse_cmd */
enum {
    P2G_EXT_NONE = 0,
    P2G_EXT_F3 = 1,
    P2G_EXT_F4 = 2,
    P2G_EXT_ARM = 3,
    P2G_EXT_SCALE = 4,
    P2G_EXT_BENCH_STATUS = 5,
    P2G_EXT_BENCH_LOCK = 6,
    P2G_EXT_BENCH_COMMIT = 7,
    P2G_EXT_BENCH_ABORT = 8
};

typedef struct { int kind, value; } p2g_ext_cmd_t;

/* ---- F3: weapon-bank planner & clean rollback ---- */
static inline const char *p2g_f3_state_name(int state)
{
    if (state == P2G_F3_PLANNED) return "planned";
    if (state == P2G_F3_NEEDS_RAID) return "needs_raid_override";
    return "idle";
}

static inline void p2g_f3_rollback(p2g_f3_state_t *st)
{
    if (!st) return;
    int keep_char = p2g_is_support_char(st->char_id) ? st->char_id : P2G_CHAR_MOIRA;
    st->state = P2G_F3_IDLE;
    st->char_id = keep_char;
    st->wclass = P2G_WCLASS_SUPPORT;
    st->needs_raid_override = 0;
    st->slot4_preserved = 1;
    st->bank_arc = "none";
    st->bank_lmt = "none";
}

static inline void p2g_f3_init(p2g_f3_state_t *st)
{
    if (!st) return;
    st->char_id = P2G_CHAR_MOIRA;
    p2g_f3_rollback(st);
}

static inline int p2g_f3_plan(p2g_f3_state_t *st, int mode, int char_id, int wclass)
{
    if (!st) return 0;
    if (mode == P2G_MODE_OFF || wclass == P2G_WCLASS_SUPPORT) {
        st->char_id = p2g_is_support_char(char_id) ? char_id : P2G_CHAR_MOIRA;
        p2g_f3_rollback(st);
        return 1;
    }
    if (!p2g_is_support_char(char_id)) {
        p2g_f3_rollback(st);
        return 0;
    }
    const p2gw_bank_t *bank = p2gw_lookup_by_wclass(wclass);
    if (!bank || !p2gw_can_use_campaign_bank(mode, char_id, wclass)) {
        st->char_id = char_id;
        p2g_f3_rollback(st);
        return 0;
    }
    int ov = p2gw_char_needs_raid_override(char_id);
    if (ov < 0) {
        p2g_f3_rollback(st);
        return 0;
    }
    st->char_id = char_id;
    st->wclass = wclass;
    st->needs_raid_override = ov;
    st->slot4_preserved = !p2g_slot_allowed_for_gun(mode, char_id, 4);
    st->bank_arc = bank->arc_name;
    st->bank_lmt = bank->stand_lmt;
    st->state = ov ? P2G_F3_NEEDS_RAID : P2G_F3_PLANNED;
    return st->slot4_preserved;
}

static inline void p2g_f3_format(const p2g_f3_state_t *st, int mode, char *out, int size)
{
    if (!st || !out || size <= 0) return;
    snprintf(out, (size_t)size,
             "p2guns f3: state %s, mode %d, char_id %d, bank %s/%s, needs_raid_override %d, slot4_preserved %d",
             p2g_f3_state_name(st->state), mode, st->char_id,
             st->bank_arc ? st->bank_arc : "none",
             st->bank_lmt ? st->bank_lmt : "none",
             st->needs_raid_override, st->slot4_preserved);
}

/* ---- F4: safe 0x7FF919 anchor verification & scaling preview ---- */
static inline void p2g_f4_init(p2g_f4_state_t *st)
{
    if (!st) return;
    st->bench_hook = 0;
    st->dry_run = 1;
    st->sig_ok = 0;
    st->sig_mismatch = 0;
    st->anchor_addr = P2G_F4_BENCH_ANCHOR;
    st->last_arm_rc = 0;
}

/* Verifies exact mov eax,[ebx+0xc]; xor edi,edi; test eax,eax at 0x7FF919 */
static inline int p2g_f4_verify_anchor(const uint8_t *bytes, size_t len, uint32_t addr)
{
    static const uint8_t expected[P2G_F4_ANCHOR_LEN] = {
        0x8B, 0x43, 0x0C, 0x33, 0xFF, 0x85, 0xC0
    };
    if (!bytes || len < P2G_F4_ANCHOR_LEN) return 0;
    if (addr != P2G_F4_BENCH_ANCHOR || addr == P2G_F4_UNSAFE_PROLOGUE) return 0;
    for (size_t i = 0; i < P2G_F4_ANCHOR_LEN; i++) {
        if (bytes[i] != expected[i]) return 0;
        if (bytes[i] == 0xE8u || bytes[i] == 0xE9u) return 0;
    }
    return 1;
}

static inline int p2g_f4_arm(p2g_f4_state_t *st, int arm, const uint8_t *bytes, size_t len, uint32_t addr)
{
    if (!st) return 0;
    if (!arm) {
        st->bench_hook = 0;
        st->dry_run = 1;
        st->last_arm_rc = 1;
        return 1;
    }
    if (!p2g_f4_verify_anchor(bytes, len, addr)) {
        st->bench_hook = 0;
        st->sig_ok = 0;
        st->sig_mismatch++;
        st->last_arm_rc = 0;
        return 0;
    }
    st->anchor_addr = addr;
    st->sig_ok = 1;
    st->bench_hook = 1;
    st->dry_run = 1; /* Remains dry-run until live trampoline is approved */
    st->last_arm_rc = 1;
    return 1;
}

static inline int p2g_f4_scale_preview(int item_count, int ammo_mult_pct, int hp_mult_pct,
                                       int loot_mode, p2g_f4_scale_t *out)
{
    if (!out || item_count < 0) return 0;
    out->base_count = item_count;
    out->ammo_scaled = p2g_scale_ammo(item_count, ammo_mult_pct);
    out->hp_scaled = p2g_scale_enemy_hp(item_count, hp_mult_pct);
    out->stack_limit = p2g_effective_stack_limit(item_count, ammo_mult_pct, loot_mode);
    return 1;
}

static inline void p2g_f4_format(const p2g_f4_state_t *st, int loot_mode, int ammo_pct,
                                 int hp_pct, const p2g_bench_tx_t *btx, const char *btx_name,
                                 char *out, int size)
{
    if (!st || !btx || !out || size <= 0) return;
    snprintf(out, (size_t)size,
             "p2guns f4: bench_hook %d, dry_run %d, anchor 0x%08x, sig_ok %d, sig_mismatch %u, "
             "loot %d, ammo %d%%, hp %d%%, bench %s (holder %d, tx %u)",
             st->bench_hook, st->dry_run, st->anchor_addr, st->sig_ok, st->sig_mismatch,
             loot_mode, ammo_pct, hp_pct, btx_name ? btx_name : "idle",
             btx->lock.holder_slot, btx->tx_id);
}

/* Parse Wave 4 extended subcommands (f3, f4, arm, scale, bench <op> [slot]) */
static inline int p2g_parse_ext_cmd(const char *arg, p2g_ext_cmd_t *out)
{
    if (!out) return 0;
    out->kind = P2G_EXT_NONE;
    out->value = 0;
    const char *s = p2g_skip_ws(arg ? arg : "");
    if (p2g_match_tok(&s, "f3")) { if (*s) return 0; out->kind = P2G_EXT_F3; return 1; }
    if (p2g_match_tok(&s, "f4")) { if (*s) return 0; out->kind = P2G_EXT_F4; return 1; }
    if (p2g_match_tok(&s, "arm") && p2g_parse_int_range(s, 0, 1, &out->value)) {
        out->kind = P2G_EXT_ARM;
        return 1;
    }
    if (p2g_match_tok(&s, "scale") && p2g_parse_int_range(s, 0, P2G_SCALE_MAX_ITEMS, &out->value)) {
        out->kind = P2G_EXT_SCALE;
        return 1;
    }
    if (p2g_match_tok(&s, "bench")) {
        if (!*s || p2g_match_tok(&s, "status")) {
            if (*s) return 0;
            out->kind = P2G_EXT_BENCH_STATUS;
            return 1;
        }
        int kind = P2G_EXT_NONE;
        if (p2g_match_tok(&s, "lock")) kind = P2G_EXT_BENCH_LOCK;
        else if (p2g_match_tok(&s, "commit")) kind = P2G_EXT_BENCH_COMMIT;
        else if (p2g_match_tok(&s, "abort")) kind = P2G_EXT_BENCH_ABORT;
        else return 0;
        if (!*s) { out->kind = kind; out->value = 0; return 1; }
        if (!p2g_parse_int_range(s, 0, 3, &out->value)) return 0;
        out->kind = kind;
        return 1;
    }
    return 0;
}

#endif /* P2GUNS_HOOKS_INC_INCLUDED */
