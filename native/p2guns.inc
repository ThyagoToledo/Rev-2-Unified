/*
 * p2guns.inc: self-contained runtime state, console command handler, F3/F4
 * safe hook adapters, and transactional workbench lock for Rev2CoopPlus.
 *
 * Included from coop_game.inc. Safe defaults at boot:
 *   mode=0 (off), loot=0 (shared), ammo=100%, hp=100%, bench_hook=0 (dry_run).
 *
 * Author: ThyagoToledo
 */
#ifndef P2GUNS_INC_INCLUDED
#define P2GUNS_INC_INCLUDED

#include <stdint.h>
#include <stdio.h>
#include "p2guns_logic.h"
#include "p2guns_hooks.inc"

#define P2G_LOG "p2guns: "

static int g_p2g_mode = P2G_DEF_MODE;
static int g_p2g_loot = P2G_DEF_LOOT;
static int g_p2g_ammo_pct = P2G_DEF_AMMO_PCT;
static int g_p2g_hp_pct = P2G_DEF_HP_PCT;
static int g_p2g_inited;
static uint32_t g_p2g_tick_seq;
static p2g_bench_tx_t g_p2g_btx;
static p2g_bench_inv_t g_p2g_live_inv;
static p2g_f3_state_t g_p2g_f3;
static p2g_f4_state_t g_p2g_f4;

static uint32_t p2g_now_ms(void)
{
#ifdef R2_H
    return (uint32_t)GetTickCount();
#else
    return ++g_p2g_tick_seq * 100u;
#endif
}

static void p2g_ensure_init(void)
{
    if (!g_p2g_inited) {
        p2g_btx_init(&g_p2g_btx);
        g_p2g_live_inv.count = 0;
        p2g_f3_init(&g_p2g_f3);
        p2g_f4_init(&g_p2g_f4);
        g_p2g_inited = 1;
    }
}

static void p2g_init(void)
{
    g_p2g_mode = P2G_DEF_MODE;
    g_p2g_loot = P2G_DEF_LOOT;
    g_p2g_ammo_pct = P2G_DEF_AMMO_PCT;
    g_p2g_hp_pct = P2G_DEF_HP_PCT;
    g_p2g_tick_seq = 0;
    p2g_btx_init(&g_p2g_btx);
    g_p2g_live_inv.count = 0;
    p2g_f3_init(&g_p2g_f3);
    p2g_f4_init(&g_p2g_f4);
    g_p2g_inited = 1;
#ifdef R2_H
    r2_log(P2G_LOG "initialized safe defaults (mode=%d loot=%d ammo=%d%% hp=%d%% bench_hook=%d)",
           g_p2g_mode, g_p2g_loot, g_p2g_ammo_pct, g_p2g_hp_pct, g_p2g_f4.bench_hook);
#endif
}

static int p2g_cfg_mode(void) { return g_p2g_mode; }
static int p2g_cfg_loot(void) { return g_p2g_loot; }
static int p2g_cfg_ammo_pct(void) { return g_p2g_ammo_pct; }
static int p2g_cfg_hp_pct(void) { return g_p2g_hp_pct; }

static const char *p2g_mode_name(int mode)
{
    if (mode == P2G_MODE_COMPACT) return "compact";
    if (mode == P2G_MODE_FULL) return "full";
    return "off";
}

static const char *p2g_btx_state_name(int state)
{
    switch (state) {
    case P2G_BTX_LOCKED: return "locked";
    case P2G_BTX_DIRTY: return "dirty";
    case P2G_BTX_COMMITTED: return "committed";
    case P2G_BTX_ABORTED: return "aborted";
    default: return "idle";
    }
}

static const char *p2g_bop_name(int rc)
{
    switch (rc) {
    case P2G_BOP_OK: return "ok";
    case P2G_BOP_BUSY: return "busy";
    case P2G_BOP_BAD_STATE: return "bad_state";
    case P2G_BOP_BAD_ARG: return "bad_arg";
    case P2G_BOP_CONFLICT: return "conflict";
    case P2G_BOP_TIMEOUT: return "timeout";
    default: return "err";
    }
}

static int p2g_bench_lock_req(int slot, uint32_t now_ms, const p2g_bench_inv_t *live)
{
    p2g_ensure_init();
    return p2g_btx_lock(&g_p2g_btx, slot, now_ms, live);
}

static int p2g_bench_equip_req(int slot, uint8_t part_idx, int weapon_idx, uint32_t now_ms)
{
    p2g_ensure_init();
    return p2g_btx_equip(&g_p2g_btx, slot, part_idx, weapon_idx, now_ms);
}

static int p2g_bench_swap_req(int slot, uint8_t part_a, uint8_t part_b, uint32_t now_ms)
{
    p2g_ensure_init();
    return p2g_btx_swap(&g_p2g_btx, slot, part_a, part_b, now_ms);
}

static int p2g_bench_commit_req(int slot, uint32_t now_ms, p2g_bench_inv_t *live_out)
{
    p2g_ensure_init();
    return p2g_btx_commit(&g_p2g_btx, slot, now_ms, live_out);
}

static int p2g_bench_abort_req(int slot, p2g_bench_inv_t *live_out)
{
    p2g_ensure_init();
    return p2g_btx_abort(&g_p2g_btx, slot, live_out);
}

static int p2g_f4_arm_live(int arm)
{
    p2g_ensure_init();
    if (!arm) return p2g_f4_arm(&g_p2g_f4, 0, NULL, 0, P2G_F4_BENCH_ANCHOR);
#ifdef R2_H
    uint8_t buf[P2G_F4_ANCHOR_LEN];
    if (!r2_safe_read((const void *)P2G_F4_BENCH_ANCHOR, buf, P2G_F4_ANCHOR_LEN))
        return p2g_f4_arm(&g_p2g_f4, 1, NULL, 0, P2G_F4_BENCH_ANCHOR);
    return p2g_f4_arm(&g_p2g_f4, 1, buf, sizeof buf, P2G_F4_BENCH_ANCHOR);
#else
    return p2g_f4_arm(&g_p2g_f4, 1, NULL, 0, P2G_F4_BENCH_ANCHOR);
#endif
}

static void p2g_format_status(char *out, int size)
{
    if (!out || size <= 0) return;
    snprintf(out, (size_t)size,
             "p2guns: mode %d (%s), loot %d (%s), ammo %d%%, hp %d%%, bench %s (holder %d, tx %u), bench_hook %d",
             g_p2g_mode, p2g_mode_name(g_p2g_mode),
             g_p2g_loot, g_p2g_loot == P2G_LOOT_EQUAL ? "equal" : "shared",
             g_p2g_ammo_pct, g_p2g_hp_pct,
             p2g_btx_state_name(g_p2g_btx.state), g_p2g_btx.lock.holder_slot,
             g_p2g_btx.tx_id, g_p2g_f4.bench_hook);
}

static void p2g_format_bench(char *out, int size)
{
    if (!out || size <= 0) return;
    snprintf(out, (size_t)size,
             "p2guns bench: state %s, last %s, holder %d, acquired_ms %u, tx %u, parts %u, timeout %u ms",
             p2g_btx_state_name(g_p2g_btx.state),
             p2g_btx_state_name(g_p2g_btx.last_result),
             g_p2g_btx.lock.holder_slot, g_p2g_btx.lock.acquired_ms,
             g_p2g_btx.tx_id, (unsigned)g_p2g_btx.staged.count, P2G_BENCH_TIMEOUT_MS);
}

static void p2g_handle_ext_cmd(const p2g_ext_cmd_t *ext, char *out, int size)
{
    int rc = 0;
    uint32_t now = p2g_now_ms();
    switch (ext->kind) {
    case P2G_EXT_F3:
        p2g_f3_format(&g_p2g_f3, g_p2g_mode, out, size);
        return;
    case P2G_EXT_F4:
        p2g_f4_format(&g_p2g_f4, g_p2g_loot, g_p2g_ammo_pct, g_p2g_hp_pct,
                      &g_p2g_btx, p2g_btx_state_name(g_p2g_btx.state), out, size);
        return;
    case P2G_EXT_ARM:
        rc = p2g_f4_arm_live(ext->value);
        snprintf(out, (size_t)size,
                 "p2guns arm %d -> %s (bench_hook %d, dry_run %d, anchor 0x%08x, sig_ok %d, sig_mismatch %u)",
                 ext->value, rc ? "ok" : "rejected", g_p2g_f4.bench_hook, g_p2g_f4.dry_run,
                 g_p2g_f4.anchor_addr, g_p2g_f4.sig_ok, g_p2g_f4.sig_mismatch);
        return;
    case P2G_EXT_SCALE: {
        p2g_f4_scale_t sc;
        p2g_f4_scale_preview(ext->value, g_p2g_ammo_pct, g_p2g_hp_pct, g_p2g_loot, &sc);
        snprintf(out, (size_t)size,
                 "p2guns scale: base %d, ammo_scaled %d (%d%%), hp_scaled %d (%d%%), stack_limit %d",
                 sc.base_count, sc.ammo_scaled, g_p2g_ammo_pct, sc.hp_scaled, g_p2g_hp_pct, sc.stack_limit);
        return;
    }
    case P2G_EXT_BENCH_LOCK:
        rc = p2g_bench_lock_req(ext->value, now, &g_p2g_live_inv);
        snprintf(out, (size_t)size, "p2guns bench lock slot %d -> %s (state %s, holder %d, tx %u)",
                 ext->value, p2g_bop_name(rc), p2g_btx_state_name(g_p2g_btx.state),
                 g_p2g_btx.lock.holder_slot, g_p2g_btx.tx_id);
        return;
    case P2G_EXT_BENCH_COMMIT:
        rc = p2g_bench_commit_req(ext->value, now, &g_p2g_live_inv);
        snprintf(out, (size_t)size, "p2guns bench commit slot %d -> %s (state %s, last %s, tx %u)",
                 ext->value, p2g_bop_name(rc), p2g_btx_state_name(g_p2g_btx.state),
                 p2g_btx_state_name(g_p2g_btx.last_result), g_p2g_btx.tx_id);
        return;
    case P2G_EXT_BENCH_ABORT:
        rc = p2g_bench_abort_req(ext->value, &g_p2g_live_inv);
        snprintf(out, (size_t)size, "p2guns bench abort slot %d -> %s (state %s, last %s, tx %u)",
                 ext->value, p2g_bop_name(rc), p2g_btx_state_name(g_p2g_btx.state),
                 p2g_btx_state_name(g_p2g_btx.last_result), g_p2g_btx.tx_id);
        return;
    default:
        p2g_format_bench(out, size);
        return;
    }
}

static void p2g_command(const char *arg, char *out, int size)
{
    p2g_ensure_init();
    if (!out || size <= 0) return;
    p2g_ext_cmd_t ext;
    if (p2g_parse_ext_cmd(arg, &ext)) {
        p2g_handle_ext_cmd(&ext, out, size);
        return;
    }
    p2g_cmd_t cmd;
    if (!p2g_parse_cmd(arg, &cmd)) {
        snprintf(out, (size_t)size,
                 "usage: net p2guns [status | mode 0..2 | loot 0..1 | ammo 100..300 | hp 100..250 | "
                 "f3 | f4 | arm 0..1 | scale <n> | bench [status|lock|commit|abort [slot]]]");
        return;
    }
    switch (cmd.kind) {
    case P2G_CMD_MODE:
        g_p2g_mode = cmd.value;
        if (g_p2g_mode == P2G_MODE_OFF) p2g_f3_rollback(&g_p2g_f3);
        else p2g_f3_plan(&g_p2g_f3, g_p2g_mode, g_p2g_f3.char_id, P2G_WCLASS_HANDGUN);
        break;
    case P2G_CMD_LOOT: g_p2g_loot = cmd.value; break;
    case P2G_CMD_AMMO: g_p2g_ammo_pct = cmd.value; break;
    case P2G_CMD_HP: g_p2g_hp_pct = cmd.value; break;
    case P2G_CMD_BENCH: p2g_format_bench(out, size); return;
    default: break;
    }
    p2g_format_status(out, size);
}

#endif /* P2GUNS_INC_INCLUDED */
