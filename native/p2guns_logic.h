/*
 * p2guns_logic.h: pure, testable rules for Rev2CoopPlus Player 2 firearms,
 * progression grants, support-tool preservation, Equal Loot pickup policy,
 * transactional workbench lock, console command parsing, and co-op scaling.
 *
 * Author: ThyagoToledo
 * License: MIT (aligned with revelations2-coop baseline)
 */
#ifndef P2GUNS_LOGIC_H
#define P2GUNS_LOGIC_H

#include <stdint.h>

/* Safe defaults (strictly match vanilla / v0.3.7 when unconfigured) */
#define P2G_DEF_MODE 0
#define P2G_DEF_LOOT 0
#define P2G_DEF_AMMO_PCT 100
#define P2G_DEF_HP_PCT 100
#define P2G_AMMO_MIN_PCT 100
#define P2G_AMMO_MAX_PCT 300
#define P2G_HP_MIN_PCT 100
#define P2G_HP_MAX_PCT 250

enum { P2G_CHAR_CLAIRE = 0, P2G_CHAR_MOIRA = 1, P2G_CHAR_BARRY = 2, P2G_CHAR_NATALIA = 3 };
enum { P2G_PART_CLAIRE = 0, P2G_PART_BARRY = 1 };
enum { P2G_MODE_OFF = 0, P2G_MODE_COMPACT = 1, P2G_MODE_FULL = 2 };
enum { P2G_LOOT_SHARED = 0, P2G_LOOT_EQUAL = 1 };

enum {
    P2G_WCLASS_SUPPORT = 0, P2G_WCLASS_HANDGUN = 1, P2G_WCLASS_SMG = 2,
    P2G_WCLASS_SHOTGUN = 3, P2G_WCLASS_RIFLE = 4, P2G_WCLASS_SNIPER = 5,
    P2G_WCLASS_MAGNUM = 6
};

enum {
    P2G_PICK_KEY = 0, P2G_PICK_FILE = 1, P2G_PICK_AMMO = 2,
    P2G_PICK_HERB = 3, P2G_PICK_PARTS = 4, P2G_PICK_WEAPON = 5,
    P2G_PICK_THROWABLE = 6
};

static inline int p2g_is_support_char(int c) { return c == P2G_CHAR_MOIRA || c == P2G_CHAR_NATALIA; }
static inline int p2g_partner_for_part(int part) { return part == P2G_PART_CLAIRE ? P2G_CHAR_MOIRA : part == P2G_PART_BARRY ? P2G_CHAR_NATALIA : -1; }

static inline int p2g_can_equip_class(int mode, int character, int wclass)
{
    if (wclass == P2G_WCLASS_SUPPORT || !p2g_is_support_char(character)) return 1;
    if (mode == P2G_MODE_OFF) return 0;
    if (character == P2G_CHAR_MOIRA) return wclass >= P2G_WCLASS_HANDGUN && wclass <= P2G_WCLASS_MAGNUM;
    /* Natalia: compact guns first to prevent height/clipping issues unless FULL */
    if (mode == P2G_MODE_COMPACT) return wclass == P2G_WCLASS_HANDGUN || wclass == P2G_WCLASS_SMG;
    return wclass >= P2G_WCLASS_HANDGUN && wclass <= P2G_WCLASS_MAGNUM;
}

/* Reserve weapon slot 4 (special) for support tool so puzzles never soft-lock */
static inline int p2g_slot_allowed_for_gun(int mode, int character, int slot_type)
{
    if (slot_type < 1 || slot_type > 4) return 0;
    if (!p2g_is_support_char(character)) return 1;
    if (mode == P2G_MODE_OFF) return 0;
    return slot_type >= 1 && slot_type <= 3;
}

/*
 * Conservative pickup classifier backed by docs/f1_item_weapon_report.md:
 * 0x0144..0x0149 throwables, 0x01xx weapons, 0x02xx ammo (excl. 0x0208 stk=1),
 * 0x03xx herbs/meds (excl. 0x0302 stk=1), 0x04xx keys. 0x08xx stays P2G_PICK_FILE
 * (shared) for API compat though IVT shows crafting mats (story.inc:81 item_unique).
 * Unknown classes (0x05xx, 0x06xx, 0x09xx..0x11xx) default to P2G_PICK_KEY.
 */
static inline int p2g_classify_item(uint32_t item_id)
{
    if (item_id >= 0x144u && item_id <= 0x149u) return P2G_PICK_THROWABLE;
    if (item_id >= 0x201u && item_id <= 0x20Au && item_id != 0x208u) return P2G_PICK_AMMO;
    if ((item_id >= 0x301u && item_id <= 0x305u) && item_id != 0x302u) return P2G_PICK_HERB;
    uint32_t cls = (item_id >> 8) & 0xFFu;
    if (cls == 1u) return P2G_PICK_WEAPON;
    if (cls == 8u) return P2G_PICK_FILE;
    return P2G_PICK_KEY;
}

static inline int p2g_pickup_consumes_remote(int loot_mode, int pickup_cat)
{
    if (loot_mode != P2G_LOOT_EQUAL) return 1;
    switch (pickup_cat) {
    case P2G_PICK_AMMO: case P2G_PICK_HERB: case P2G_PICK_PARTS: case P2G_PICK_THROWABLE: return 0;
    default: return 1;
    }
}

/* Round up so small pickups (e.g. 1 magnum round) still benefit at 150% */
static inline int p2g_scale_ammo(int base_count, int mult_pct)
{
    if (base_count <= 0) return 0;
    if (mult_pct < P2G_AMMO_MIN_PCT) mult_pct = P2G_AMMO_MIN_PCT;
    if (mult_pct > P2G_AMMO_MAX_PCT) mult_pct = P2G_AMMO_MAX_PCT;
    int64_t scaled = ((int64_t)base_count * (int64_t)mult_pct + 99) / 100;
    return scaled > 2147483647 ? 2147483647 : (int)scaled;
}

static inline int p2g_scale_enemy_hp(int base_hp, int mult_pct)
{
    if (base_hp <= 0) return base_hp;
    if (mult_pct < P2G_HP_MIN_PCT) mult_pct = P2G_HP_MIN_PCT;
    if (mult_pct > P2G_HP_MAX_PCT) mult_pct = P2G_HP_MAX_PCT;
    int64_t scaled = ((int64_t)base_hp * (int64_t)mult_pct + 50) / 100;
    return scaled > 2147483647 ? 2147483647 : (int)scaled;
}

static inline int p2g_effective_stack_limit(int vanilla_limit, int ammo_mult_pct, int loot_mode)
{
    (void)loot_mode;
    if (vanilla_limit <= 0 || ammo_mult_pct <= P2G_AMMO_MIN_PCT) return vanilla_limit;
    if (ammo_mult_pct > P2G_AMMO_MAX_PCT) ammo_mult_pct = P2G_AMMO_MAX_PCT;
    int64_t scaled = ((int64_t)vanilla_limit * (int64_t)ammo_mult_pct + 99) / 100;
    return scaled > 999 ? 999 : (scaled < vanilla_limit ? vanilla_limit : (int)scaled);
}

/* ---- Progression table: equivalent weapons for P2 without stealing P1's ---- */
typedef struct {
    uint8_t episode, part, support_char, wclass, target_slot, compact_class;
} p2g_prog_rule_t;

typedef struct {
    int grant;       /* 1 = grant independent copy to P2, 0 = none */
    int p2_char;     /* Target support char or -1 */
    int grant_class; /* Resolved P2G_WCLASS_* or -1 */
    int target_slot; /* 1..3 (never 4) or 0 */
    int consume_p1;  /* Always 0: never takes P1's weapon */
} p2g_prog_grant_t;

static inline p2g_prog_grant_t p2g_prog_resolve(int mode, int episode, int part, int p1_wclass, int p2_has_equiv)
{
    /* Kept inside function to avoid -Wunused-const-variable in other TUs */
    static const p2g_prog_rule_t rules[] = {
        {1, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_HANDGUN, 1, 0},
        {1, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SHOTGUN, 2, 0},
        {1, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN, 1, 0},
        {1, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_RIFLE,   2, P2G_WCLASS_SMG},
        {1, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM,  3, 0},
        {2, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_HANDGUN, 1, 0},
        {2, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SMG,     2, 0},
        {2, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SHOTGUN, 2, 0},
        {2, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SNIPER,  3, 0},
        {2, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN, 1, 0},
        {2, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_SMG,     2, 0},
        {2, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_RIFLE,   2, P2G_WCLASS_SMG},
        {2, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM,  3, 0},
        {3, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_HANDGUN, 1, 0},
        {3, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SMG,     2, 0},
        {3, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SHOTGUN, 2, 0},
        {3, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SNIPER,  3, 0},
        {3, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_MAGNUM,  3, 0},
        {3, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN, 1, 0},
        {3, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_SMG,     2, 0},
        {3, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_RIFLE,   2, P2G_WCLASS_SMG},
        {3, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_SHOTGUN, 3, 0},
        {3, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM,  3, 0},
        {4, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_HANDGUN, 1, 0},
        {4, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SMG,     2, 0},
        {4, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SHOTGUN, 2, 0},
        {4, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_RIFLE,   2, 0},
        {4, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_SNIPER,  3, 0},
        {4, P2G_PART_CLAIRE, P2G_CHAR_MOIRA,   P2G_WCLASS_MAGNUM,  3, 0},
        {4, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN, 1, 0},
        {4, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_SMG,     2, 0},
        {4, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_RIFLE,   2, P2G_WCLASS_SMG},
        {4, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_SHOTGUN, 3, 0},
        {4, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_SNIPER,  3, 0},
        {4, P2G_PART_BARRY,  P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM,  3, 0}
    };
    p2g_prog_grant_t out = {0, -1, -1, 0, 0};
    if (mode == P2G_MODE_OFF || p2_has_equiv) return out;
    if (episode < 1 || episode > 4 || (part != P2G_PART_CLAIRE && part != P2G_PART_BARRY)) return out;
    if (p1_wclass < P2G_WCLASS_HANDGUN || p1_wclass > P2G_WCLASS_MAGNUM) return out;
    for (uint32_t i = 0; i < (uint32_t)(sizeof(rules) / sizeof(rules[0])); i++) {
        const p2g_prog_rule_t *r = &rules[i];
        if (r->episode != episode || r->part != part || r->wclass != p1_wclass) continue;
        int chosen = p2g_can_equip_class(mode, r->support_char, r->wclass) ? r->wclass
                   : (r->compact_class && p2g_can_equip_class(mode, r->support_char, r->compact_class)) ? r->compact_class : -1;
        if (chosen < 0 || !p2g_slot_allowed_for_gun(mode, r->support_char, r->target_slot)) return out;
        out.grant = 1, out.p2_char = r->support_char, out.grant_class = chosen;
        out.target_slot = r->target_slot, out.consume_p1 = 0;
        return out;
    }
    return out;
}

/* ---- Host-authoritative mutual exclusion for the weapon bench ---- */
#define P2G_BENCH_TIMEOUT_MS 120000u
#define P2G_BENCH_MAX_PARTS 16u
#define P2G_BENCH_MAX_WEAPS 4

typedef struct { int holder_slot; uint32_t acquired_ms; } p2g_bench_lock_t;

static inline void p2g_bench_init(p2g_bench_lock_t *l) { l->holder_slot = -1; l->acquired_ms = 0; }

static inline int p2g_bench_try_acquire(p2g_bench_lock_t *l, int slot, uint32_t now_ms)
{
    if (slot < 0 || slot > 3) return 0;
    if (l->holder_slot == slot) { l->acquired_ms = now_ms; return 1; }
    if (l->holder_slot >= 0 && (now_ms - l->acquired_ms) < P2G_BENCH_TIMEOUT_MS) return 0;
    l->holder_slot = slot, l->acquired_ms = now_ms;
    return 1;
}

static inline int p2g_bench_release(p2g_bench_lock_t *l, int slot)
{
    if (l->holder_slot != slot) return 0;
    l->holder_slot = -1, l->acquired_ms = 0;
    return 1;
}

/* ---- Transactional bench FSM (LOCK -> SWAP/EQUIP -> COMMIT/ABORT) ---- */
enum { P2G_BTX_IDLE = 0, P2G_BTX_LOCKED = 1, P2G_BTX_DIRTY = 2, P2G_BTX_COMMITTED = 3, P2G_BTX_ABORTED = 4 };
enum { P2G_BOP_OK = 0, P2G_BOP_BUSY = 1, P2G_BOP_BAD_STATE = 2, P2G_BOP_BAD_ARG = 3, P2G_BOP_CONFLICT = 4, P2G_BOP_TIMEOUT = 5 };

typedef struct { uint16_t part_id; int8_t owner_slot, weapon_idx; } p2g_part_rec_t;
typedef struct { p2g_part_rec_t parts[P2G_BENCH_MAX_PARTS]; uint8_t count; } p2g_bench_inv_t;
typedef struct {
    p2g_bench_lock_t lock;
    int state, last_result;
    uint32_t tx_id, checksum;
    p2g_bench_inv_t base, staged;
} p2g_bench_tx_t;

static inline uint32_t p2g_btx_hash(const p2g_bench_inv_t *inv)
{
    uint32_t h = 2166136261u ^ inv->count;
    for (uint8_t i = 0; i < inv->count && i < P2G_BENCH_MAX_PARTS; i++)
        h = (h ^ inv->parts[i].part_id) * 16777619u;
    return h;
}

static inline int p2g_btx_inv_valid(const p2g_bench_inv_t *inv)
{
    if (!inv || inv->count > P2G_BENCH_MAX_PARTS) return 0;
    for (uint8_t i = 0; i < inv->count; i++) {
        const p2g_part_rec_t *p = &inv->parts[i];
        if (p->owner_slot < -1 || p->owner_slot > 3 || p->weapon_idx < -1 || p->weapon_idx >= P2G_BENCH_MAX_WEAPS) return 0;
        if ((p->owner_slot == -1) != (p->weapon_idx == -1)) return 0;
    }
    return 1;
}

static inline int p2g_btx_conserved(const p2g_bench_tx_t *tx)
{
    if (!p2g_btx_inv_valid(&tx->staged) || tx->base.count != tx->staged.count) return 0;
    if (p2g_btx_hash(&tx->staged) != tx->checksum) return 0;
    for (uint8_t i = 0; i < tx->base.count; i++)
        if (tx->base.parts[i].part_id != tx->staged.parts[i].part_id) return 0;
    return 1;
}

static inline void p2g_btx_init(p2g_bench_tx_t *tx)
{
    p2g_bench_init(&tx->lock);
    tx->state = P2G_BTX_IDLE, tx->last_result = P2G_BTX_IDLE;
    tx->tx_id = 0, tx->checksum = 0, tx->base.count = 0, tx->staged.count = 0;
}

static inline void p2g_btx_finish(p2g_bench_tx_t *tx, int outcome)
{
    tx->lock.holder_slot = -1, tx->lock.acquired_ms = 0;
    tx->last_result = outcome, tx->state = P2G_BTX_IDLE;
}

static inline int p2g_btx_lock(p2g_bench_tx_t *tx, int slot, uint32_t now_ms, const p2g_bench_inv_t *live)
{
    if (!tx || slot < 0 || slot > 3 || !p2g_btx_inv_valid(live)) return P2G_BOP_BAD_ARG;
    if (tx->state != P2G_BTX_IDLE) {
        if (tx->lock.holder_slot == slot) return P2G_BOP_BAD_STATE;
        if ((now_ms - tx->lock.acquired_ms) < P2G_BENCH_TIMEOUT_MS) return P2G_BOP_BUSY;
        p2g_btx_finish(tx, P2G_BTX_ABORTED); /* Stale lock expired: discard uncommitted state */
    }
    tx->lock.holder_slot = slot, tx->lock.acquired_ms = now_ms;
    tx->base = *live, tx->staged = *live, tx->checksum = p2g_btx_hash(live);
    tx->tx_id++, tx->state = P2G_BTX_LOCKED;
    return P2G_BOP_OK;
}

static inline int p2g_btx_check_owner(p2g_bench_tx_t *tx, int slot, uint32_t now_ms)
{
    if (!tx || slot < 0 || slot > 3) return P2G_BOP_BAD_ARG;
    if ((tx->state != P2G_BTX_LOCKED && tx->state != P2G_BTX_DIRTY) || tx->lock.holder_slot != slot)
        return P2G_BOP_BAD_STATE;
    if ((now_ms - tx->lock.acquired_ms) >= P2G_BENCH_TIMEOUT_MS) {
        p2g_btx_finish(tx, P2G_BTX_ABORTED);
        return P2G_BOP_TIMEOUT;
    }
    return P2G_BOP_OK;
}

static inline int p2g_btx_equip(p2g_bench_tx_t *tx, int slot, uint8_t idx, int weapon_idx, uint32_t now_ms)
{
    int rc = p2g_btx_check_owner(tx, slot, now_ms);
    if (rc != P2G_BOP_OK) return rc;
    if (idx >= tx->staged.count || weapon_idx < -1 || weapon_idx >= P2G_BENCH_MAX_WEAPS) return P2G_BOP_BAD_ARG;
    p2g_part_rec_t *p = &tx->staged.parts[idx];
    if (weapon_idx >= 0 && p->owner_slot != -1 && p->owner_slot != slot) return P2G_BOP_CONFLICT;
    if (weapon_idx == -1 && p->owner_slot != slot) return P2G_BOP_CONFLICT;
    p->owner_slot = (weapon_idx >= 0) ? (int8_t)slot : (int8_t)-1;
    p->weapon_idx = (int8_t)weapon_idx;
    tx->state = P2G_BTX_DIRTY;
    return P2G_BOP_OK;
}

static inline int p2g_btx_swap(p2g_bench_tx_t *tx, int slot, uint8_t a, uint8_t b, uint32_t now_ms)
{
    int rc = p2g_btx_check_owner(tx, slot, now_ms);
    if (rc != P2G_BOP_OK) return rc;
    if (a >= tx->staged.count || b >= tx->staged.count || a == b) return P2G_BOP_BAD_ARG;
    p2g_part_rec_t *pa = &tx->staged.parts[a], *pb = &tx->staged.parts[b];
    if ((pa->owner_slot != -1 && pa->owner_slot != slot) || (pb->owner_slot != -1 && pb->owner_slot != slot))
        return P2G_BOP_CONFLICT;
    int8_t os = pa->owner_slot, wi = pa->weapon_idx;
    pa->owner_slot = pb->owner_slot, pa->weapon_idx = pb->weapon_idx;
    pb->owner_slot = os, pb->weapon_idx = wi;
    tx->state = P2G_BTX_DIRTY;
    return P2G_BOP_OK;
}

static inline int p2g_btx_commit(p2g_bench_tx_t *tx, int slot, uint32_t now_ms, p2g_bench_inv_t *live_out)
{
    if (!live_out) return P2G_BOP_BAD_ARG;
    int rc = p2g_btx_check_owner(tx, slot, now_ms);
    if (rc != P2G_BOP_OK) { if (rc == P2G_BOP_TIMEOUT) *live_out = tx->base; return rc; }
    if (!p2g_btx_conserved(tx)) {
        *live_out = tx->base;
        p2g_btx_finish(tx, P2G_BTX_ABORTED);
        return P2G_BOP_CONFLICT;
    }
    *live_out = tx->staged;
    p2g_btx_finish(tx, P2G_BTX_COMMITTED);
    return P2G_BOP_OK;
}

static inline int p2g_btx_abort(p2g_bench_tx_t *tx, int slot, p2g_bench_inv_t *live_out)
{
    if (!tx || slot < 0 || slot > 3) return P2G_BOP_BAD_ARG;
    if ((tx->state != P2G_BTX_LOCKED && tx->state != P2G_BTX_DIRTY) || tx->lock.holder_slot != slot)
        return P2G_BOP_BAD_STATE;
    if (live_out) *live_out = tx->base;
    p2g_btx_finish(tx, P2G_BTX_ABORTED);
    return P2G_BOP_OK;
}

/* ---- Pure parser for `net p2guns` console subcommands ---- */
enum { P2G_CMD_INVALID = 0, P2G_CMD_STATUS = 1, P2G_CMD_MODE = 2, P2G_CMD_LOOT = 3, P2G_CMD_AMMO = 4, P2G_CMD_HP = 5, P2G_CMD_BENCH = 6 };
typedef struct { int kind, value; } p2g_cmd_t;

static inline int p2g_is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static inline const char *p2g_skip_ws(const char *s) { while (*s && p2g_is_space(*s)) s++; return s; }

static inline int p2g_match_tok(const char **sp, const char *tok)
{
    const char *s = *sp;
    while (*tok && *s == *tok) s++, tok++;
    if (*tok || (*s && !p2g_is_space(*s))) return 0;
    *sp = p2g_skip_ws(s);
    return 1;
}

static inline int p2g_parse_int_range(const char *s, int lo, int hi, int *out)
{
    int neg = 0, digits = 0;
    int64_t val = 0;
    s = p2g_skip_ws(s);
    if (*s == '-') { if (lo >= 0) return 0; neg = 1; s++; }
    while (*s >= '0' && *s <= '9') {
        digits = 1, val = val * 10 + (int64_t)(*s - '0');
        if (val > 1000000) return 0;
        s++;
    }
    s = p2g_skip_ws(s);
    if (!digits || *s != '\0') return 0;
    if (neg) val = -val;
    if (val < lo || val > hi) return 0;
    *out = (int)val;
    return 1;
}

static inline int p2g_parse_cmd(const char *arg, p2g_cmd_t *out)
{
    if (!out) return 0;
    out->kind = P2G_CMD_INVALID, out->value = 0;
    const char *s = p2g_skip_ws(arg ? arg : "");
    if (!*s || p2g_match_tok(&s, "status")) { if (*s) return 0; out->kind = P2G_CMD_STATUS; return 1; }
    if (p2g_match_tok(&s, "bench")) { if (*s) return 0; out->kind = P2G_CMD_BENCH; return 1; }
    if (p2g_match_tok(&s, "mode") && p2g_parse_int_range(s, 0, 2, &out->value)) { out->kind = P2G_CMD_MODE; return 1; }
    if (p2g_match_tok(&s, "loot") && p2g_parse_int_range(s, 0, 1, &out->value)) { out->kind = P2G_CMD_LOOT; return 1; }
    if (p2g_match_tok(&s, "ammo") && p2g_parse_int_range(s, P2G_AMMO_MIN_PCT, P2G_AMMO_MAX_PCT, &out->value)) { out->kind = P2G_CMD_AMMO; return 1; }
    if (p2g_match_tok(&s, "hp") && p2g_parse_int_range(s, P2G_HP_MIN_PCT, P2G_HP_MAX_PCT, &out->value)) { out->kind = P2G_CMD_HP; return 1; }
    return 0;
}

#endif /* P2GUNS_LOGIC_H */
