/*
 * test_p2guns.c: unit tests for native/p2guns_logic.h and native/p2guns.inc
 * (including negative checks for P2G_MODE_OFF, bench concurrency/duplication,
 * tampering rollback, timeout expiration, and strict console command parsing).
 *
 * Author: ThyagoToledo
 */
#include <stdio.h>
#include <string.h>
#include "../native/p2guns.inc"
#include "../native/p2guns_weapons.h"

static int g_checks, g_fails;
#define CHECK(expr) do { \
    g_checks++; \
    if (!(expr)) { \
        g_fails++; \
        printf("FAIL line %d: %s\n", __LINE__, #expr); \
    } \
} while (0)

static void test_weapon_policy_and_scaling(void)
{
    /* Mode OFF strictly preserves vanilla/v0.3.7 support-only behavior */
    CHECK(!p2g_can_equip_class(P2G_MODE_OFF, P2G_CHAR_MOIRA, P2G_WCLASS_HANDGUN));
    CHECK(!p2g_can_equip_class(P2G_MODE_OFF, P2G_CHAR_NATALIA, P2G_WCLASS_SMG));
    CHECK(p2g_can_equip_class(P2G_MODE_OFF, P2G_CHAR_MOIRA, P2G_WCLASS_SUPPORT));
    CHECK(p2g_can_equip_class(P2G_MODE_OFF, P2G_CHAR_NATALIA, P2G_WCLASS_SUPPORT));
    CHECK(p2g_can_equip_class(P2G_MODE_OFF, P2G_CHAR_CLAIRE, P2G_WCLASS_SHOTGUN));
    CHECK(p2g_can_equip_class(P2G_MODE_OFF, P2G_CHAR_BARRY, P2G_WCLASS_MAGNUM));
    CHECK(!p2g_slot_allowed_for_gun(P2G_MODE_OFF, P2G_CHAR_MOIRA, 1));

    /* Mode COMPACT: Moira full arsenal; Natalia compact weapons first */
    CHECK(p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, P2G_WCLASS_HANDGUN));
    CHECK(p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, P2G_WCLASS_SHOTGUN));
    CHECK(p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, P2G_WCLASS_RIFLE));
    CHECK(p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, P2G_WCLASS_MAGNUM));
    CHECK(p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN));
    CHECK(p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_SMG));
    CHECK(!p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_SHOTGUN));
    CHECK(!p2g_can_equip_class(P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_SNIPER));

    /* Mode FULL: Natalia also gets heavy weapons */
    CHECK(p2g_can_equip_class(P2G_MODE_FULL, P2G_CHAR_NATALIA, P2G_WCLASS_SHOTGUN));
    CHECK(p2g_can_equip_class(P2G_MODE_FULL, P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM));

    /* Slot 4 reserved for support tools on Moira/Natalia */
    CHECK(p2g_slot_allowed_for_gun(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, 1));
    CHECK(p2g_slot_allowed_for_gun(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, 3));
    CHECK(!p2g_slot_allowed_for_gun(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, 4));
    CHECK(!p2g_slot_allowed_for_gun(P2G_MODE_FULL, P2G_CHAR_NATALIA, 4));
    CHECK(!p2g_slot_allowed_for_gun(P2G_MODE_FULL, P2G_CHAR_CLAIRE, 0));
    CHECK(p2g_slot_allowed_for_gun(P2G_MODE_FULL, P2G_CHAR_CLAIRE, 4));

    /* Equal Loot rules and conservative item classification */
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_SHARED, P2G_PICK_AMMO) == 1);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_SHARED, P2G_PICK_HERB) == 1);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_AMMO) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_HERB) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_PARTS) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_THROWABLE) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_KEY) == 1);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_FILE) == 1);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, P2G_PICK_WEAPON) == 1);
    CHECK(p2g_classify_item(0x0147u) == P2G_PICK_THROWABLE);
    CHECK(p2g_classify_item(0x0101u) == P2G_PICK_WEAPON);
    CHECK(p2g_classify_item(0x0201u) == P2G_PICK_AMMO);
    CHECK(p2g_classify_item(0x020Au) == P2G_PICK_AMMO);
    CHECK(p2g_classify_item(0x0208u) == P2G_PICK_KEY); /* holdout stk=1 */
    CHECK(p2g_classify_item(0x0301u) == P2G_PICK_HERB);
    CHECK(p2g_classify_item(0x0304u) == P2G_PICK_HERB);
    CHECK(p2g_classify_item(0x0302u) == P2G_PICK_KEY); /* holdout stk=1 */
    CHECK(p2g_classify_item(0x0401u) == P2G_PICK_KEY);
    CHECK(p2g_classify_item(0x0501u) == P2G_PICK_KEY); /* unverified -> shared */
    CHECK(p2g_classify_item(0x0601u) == P2G_PICK_KEY); /* unverified -> shared */
    CHECK(p2g_classify_item(0x0802u) == P2G_PICK_FILE); /* shared compat */
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, p2g_classify_item(0x0147u)) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, p2g_classify_item(0x0201u)) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, p2g_classify_item(0x0301u)) == 0);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_EQUAL, p2g_classify_item(0x0501u)) == 1);
    CHECK(p2g_pickup_consumes_remote(P2G_LOOT_SHARED, p2g_classify_item(0x0201u)) == 1);

    /* Scaling and clamping */
    CHECK(p2g_scale_ammo(10, 100) == 10);
    CHECK(p2g_scale_ammo(10, 150) == 15);
    CHECK(p2g_scale_ammo(10, 200) == 20);
    CHECK(p2g_scale_ammo(1, 150) == 2);
    CHECK(p2g_scale_ammo(10, 50) == 10);
    CHECK(p2g_scale_ammo(10, 900) == 30);
    CHECK(p2g_scale_ammo(2000000000, 300) == 2147483647); /* no int overflow */
    CHECK(p2g_scale_enemy_hp(1000, 100) == 1000);
    CHECK(p2g_scale_enemy_hp(1000, 130) == 1300);
    CHECK(p2g_scale_enemy_hp(1000, 150) == 1500);
    CHECK(p2g_scale_enemy_hp(1000, 500) == 2500);
    CHECK(p2g_scale_enemy_hp(2000000000, 250) == 2147483647); /* no int overflow */
    CHECK(p2g_effective_stack_limit(50, 100, P2G_LOOT_SHARED) == 50);
    CHECK(p2g_effective_stack_limit(50, 200, P2G_LOOT_SHARED) == 100);
    CHECK(p2g_effective_stack_limit(50, 900, P2G_LOOT_SHARED) == 150); /* clamped 300% */
    CHECK(p2g_effective_stack_limit(2000000000, 300, P2G_LOOT_SHARED) == 999); /* no int overflow */
    CHECK(p2g_effective_stack_limit(600, 200, P2G_LOOT_SHARED) == 999);
}

static void test_progression(void)
{
    CHECK(p2g_partner_for_part(P2G_PART_CLAIRE) == P2G_CHAR_MOIRA);
    CHECK(p2g_partner_for_part(P2G_PART_BARRY) == P2G_CHAR_NATALIA);
    CHECK(p2g_partner_for_part(2) == -1);

    /* Mode OFF grants nothing across episodes/parts */
    p2g_prog_grant_t g = p2g_prog_resolve(P2G_MODE_OFF, 1, P2G_PART_CLAIRE, P2G_WCLASS_HANDGUN, 0);
    CHECK(!g.grant && !g.consume_p1);
    g = p2g_prog_resolve(P2G_MODE_OFF, 4, P2G_PART_BARRY, P2G_WCLASS_MAGNUM, 0);
    CHECK(!g.grant && !g.consume_p1);

    /* Ep1 Claire+Moira: independent equivalent grant, never consumes P1 */
    g = p2g_prog_resolve(P2G_MODE_COMPACT, 1, P2G_PART_CLAIRE, P2G_WCLASS_SHOTGUN, 0);
    CHECK(g.grant && g.p2_char == P2G_CHAR_MOIRA && g.grant_class == P2G_WCLASS_SHOTGUN);
    CHECK(g.target_slot == 2 && g.consume_p1 == 0);

    /* Already owns equivalent -> idempotent (no duplicate grant) */
    g = p2g_prog_resolve(P2G_MODE_COMPACT, 1, P2G_PART_CLAIRE, P2G_WCLASS_SHOTGUN, 1);
    CHECK(!g.grant && g.consume_p1 == 0);

    /* Ep1 Barry+Natalia COMPACT: Rifle downgrades to SMG; Magnum skipped */
    g = p2g_prog_resolve(P2G_MODE_COMPACT, 1, P2G_PART_BARRY, P2G_WCLASS_RIFLE, 0);
    CHECK(g.grant && g.p2_char == P2G_CHAR_NATALIA && g.grant_class == P2G_WCLASS_SMG);
    CHECK(g.target_slot == 2 && g.consume_p1 == 0);
    g = p2g_prog_resolve(P2G_MODE_COMPACT, 1, P2G_PART_BARRY, P2G_WCLASS_MAGNUM, 0);
    CHECK(!g.grant && g.consume_p1 == 0);

    /* Ep1/Ep4 Barry+Natalia FULL: heavy weapons unlocked, slot never 4 */
    g = p2g_prog_resolve(P2G_MODE_FULL, 1, P2G_PART_BARRY, P2G_WCLASS_MAGNUM, 0);
    CHECK(g.grant && g.grant_class == P2G_WCLASS_MAGNUM && g.target_slot == 3 && !g.consume_p1);
    g = p2g_prog_resolve(P2G_MODE_FULL, 4, P2G_PART_BARRY, P2G_WCLASS_SNIPER, 0);
    CHECK(g.grant && g.grant_class == P2G_WCLASS_SNIPER && g.target_slot == 3 && !g.consume_p1);

    /* Ep3 Claire+Moira full range check & invalid inputs */
    g = p2g_prog_resolve(P2G_MODE_COMPACT, 3, P2G_PART_CLAIRE, P2G_WCLASS_MAGNUM, 0);
    CHECK(g.grant && g.grant_class == P2G_WCLASS_MAGNUM && g.target_slot == 3 && !g.consume_p1);
    CHECK(!p2g_prog_resolve(P2G_MODE_FULL, 0, P2G_PART_CLAIRE, P2G_WCLASS_HANDGUN, 0).grant);
    CHECK(!p2g_prog_resolve(P2G_MODE_FULL, 5, P2G_PART_CLAIRE, P2G_WCLASS_HANDGUN, 0).grant);
    CHECK(!p2g_prog_resolve(P2G_MODE_FULL, 2, 9, P2G_WCLASS_HANDGUN, 0).grant);
    CHECK(!p2g_prog_resolve(P2G_MODE_FULL, 2, P2G_PART_CLAIRE, P2G_WCLASS_SUPPORT, 0).grant);

    /* Invariant sweep: every valid ep/part/mode/class keeps slot 1..3 and consume_p1 == 0 */
    for (int ep = 1; ep <= 4; ep++) {
        for (int part = 0; part <= 1; part++) {
            for (int wc = P2G_WCLASS_HANDGUN; wc <= P2G_WCLASS_MAGNUM; wc++) {
                p2g_prog_grant_t r = p2g_prog_resolve(P2G_MODE_FULL, ep, part, wc, 0);
                CHECK(r.consume_p1 == 0);
                if (r.grant)
                    CHECK(r.target_slot >= 1 && r.target_slot <= 3);
            }
        }
    }
}

static p2g_bench_inv_t make_sample_inv(void)
{
    p2g_bench_inv_t inv;
    memset(&inv, 0, sizeof inv);
    inv.count = 3;
    inv.parts[0] = (p2g_part_rec_t){0x0601u, 0, 0};  /* P1 weapon 0 */
    inv.parts[1] = (p2g_part_rec_t){0x0601u, -1, -1}; /* Duplicate part ID in stash */
    inv.parts[2] = (p2g_part_rec_t){0x0602u, 1, 0};  /* P2 weapon 0 */
    return inv;
}

static void test_bench_lock_and_tx(void)
{
    /* Legacy lock helper remains intact */
    p2g_bench_lock_t lock;
    p2g_bench_init(&lock);
    CHECK(p2g_bench_try_acquire(&lock, 0, 1000));
    CHECK(p2g_bench_try_acquire(&lock, 0, 1500));
    CHECK(!p2g_bench_try_acquire(&lock, 1, 2000));
    CHECK(!p2g_bench_release(&lock, 1));
    CHECK(p2g_bench_release(&lock, 0));
    CHECK(p2g_bench_try_acquire(&lock, 1, 2500));
    CHECK(!p2g_bench_try_acquire(&lock, 0, 2500 + P2G_BENCH_TIMEOUT_MS - 1));
    CHECK(p2g_bench_try_acquire(&lock, 0, 2500 + P2G_BENCH_TIMEOUT_MS));

    /* Invalid inventory rejected before lock */
    p2g_bench_tx_t tx;
    p2g_btx_init(&tx);
    p2g_bench_inv_t bad = make_sample_inv();
    bad.parts[1].weapon_idx = 0; /* Illegal: stash owner with weapon index */
    CHECK(p2g_btx_lock(&tx, 0, 100, &bad) == P2G_BOP_BAD_ARG);
    CHECK(tx.state == P2G_BTX_IDLE);

    /* Happy path: LOCK -> EQUIP -> SWAP -> COMMIT */
    p2g_bench_inv_t live = make_sample_inv();
    CHECK(p2g_btx_lock(&tx, 0, 1000, &live) == P2G_BOP_OK);
    CHECK(tx.state == P2G_BTX_LOCKED && tx.tx_id == 1);
    /* Concurrency negative checks while P1 holds lock */
    CHECK(p2g_btx_lock(&tx, 1, 1100, &live) == P2G_BOP_BUSY);
    CHECK(p2g_btx_lock(&tx, 0, 1100, &live) == P2G_BOP_BAD_STATE);
    CHECK(p2g_btx_equip(&tx, 1, 1, 1, 1100) == P2G_BOP_BAD_STATE);
    CHECK(p2g_btx_commit(&tx, 1, 1100, &live) == P2G_BOP_BAD_STATE);
    CHECK(p2g_btx_abort(&tx, 1, &live) == P2G_BOP_BAD_STATE);
    /* Cannot steal P2's part or unequip stash part */
    CHECK(p2g_btx_equip(&tx, 0, 2, 1, 1200) == P2G_BOP_CONFLICT);
    CHECK(p2g_btx_swap(&tx, 0, 0, 2, 1200) == P2G_BOP_CONFLICT);
    CHECK(p2g_btx_equip(&tx, 0, 1, -1, 1200) == P2G_BOP_CONFLICT);
    /* Valid equip from stash + swap own parts */
    CHECK(p2g_btx_equip(&tx, 0, 1, 1, 1200) == P2G_BOP_OK);
    CHECK(tx.state == P2G_BTX_DIRTY);
    CHECK(p2g_btx_swap(&tx, 0, 0, 1, 1300) == P2G_BOP_OK);
    CHECK(p2g_btx_commit(&tx, 0, 1400, &live) == P2G_BOP_OK);
    CHECK(tx.state == P2G_BTX_IDLE && tx.last_result == P2G_BTX_COMMITTED);
    CHECK(live.count == 3);
    CHECK(live.parts[0].owner_slot == 0 && live.parts[0].weapon_idx == 1);
    CHECK(live.parts[1].owner_slot == 0 && live.parts[1].weapon_idx == 0);
    CHECK(live.parts[2].owner_slot == 1 && live.parts[2].weapon_idx == 0);

    /* Abort restores snapshot (no partial write) */
    p2g_bench_inv_t saved = live;
    CHECK(p2g_btx_lock(&tx, 1, 2000, &live) == P2G_BOP_OK);
    CHECK(p2g_btx_equip(&tx, 1, 2, -1, 2100) == P2G_BOP_OK);
    CHECK(p2g_btx_abort(&tx, 1, &live) == P2G_BOP_OK);
    CHECK(tx.state == P2G_BTX_IDLE && tx.last_result == P2G_BTX_ABORTED);
    CHECK(memcmp(&live, &saved, sizeof live) == 0);

    /* Tampering/duplication caught at commit -> rollback */
    CHECK(p2g_btx_lock(&tx, 0, 3000, &live) == P2G_BOP_OK);
    tx.staged.count = 4;
    tx.staged.parts[3] = tx.staged.parts[0];
    CHECK(p2g_btx_commit(&tx, 0, 3100, &live) == P2G_BOP_CONFLICT);
    CHECK(tx.state == P2G_BTX_IDLE && tx.last_result == P2G_BTX_ABORTED);
    CHECK(live.count == 3 && memcmp(&live, &saved, sizeof live) == 0);

    /* Timeout expires commit and allows partner takeover */
    CHECK(p2g_btx_lock(&tx, 0, 5000, &live) == P2G_BOP_OK);
    CHECK(p2g_btx_equip(&tx, 0, 0, 2, 5100) == P2G_BOP_OK);
    CHECK(p2g_btx_commit(&tx, 0, 5000 + P2G_BENCH_TIMEOUT_MS, &live) == P2G_BOP_TIMEOUT);
    CHECK(tx.state == P2G_BTX_IDLE && tx.last_result == P2G_BTX_ABORTED);
    CHECK(memcmp(&live, &saved, sizeof live) == 0);
    /* Stale lock auto-abort on partner acquire */
    CHECK(p2g_btx_lock(&tx, 0, 6000, &live) == P2G_BOP_OK);
    CHECK(p2g_btx_lock(&tx, 1, 6000 + P2G_BENCH_TIMEOUT_MS - 1, &live) == P2G_BOP_BUSY);
    CHECK(p2g_btx_lock(&tx, 1, 6000 + P2G_BENCH_TIMEOUT_MS, &live) == P2G_BOP_OK);
    CHECK(tx.lock.holder_slot == 1);
    CHECK(p2g_btx_abort(&tx, 1, &live) == P2G_BOP_OK);
}

static void test_parser_and_inc(void)
{
    p2g_cmd_t c;
    CHECK(p2g_parse_cmd("", &c) && c.kind == P2G_CMD_STATUS);
    CHECK(p2g_parse_cmd("  status  ", &c) && c.kind == P2G_CMD_STATUS);
    CHECK(p2g_parse_cmd("bench", &c) && c.kind == P2G_CMD_BENCH);
    CHECK(p2g_parse_cmd("mode 0", &c) && c.kind == P2G_CMD_MODE && c.value == 0);
    CHECK(p2g_parse_cmd("mode 2", &c) && c.kind == P2G_CMD_MODE && c.value == 2);
    CHECK(p2g_parse_cmd("loot 1", &c) && c.kind == P2G_CMD_LOOT && c.value == 1);
    CHECK(p2g_parse_cmd("ammo 100", &c) && c.kind == P2G_CMD_AMMO && c.value == 100);
    CHECK(p2g_parse_cmd("ammo 300", &c) && c.kind == P2G_CMD_AMMO && c.value == 300);
    CHECK(p2g_parse_cmd("hp 100", &c) && c.kind == P2G_CMD_HP && c.value == 100);
    CHECK(p2g_parse_cmd("hp 250", &c) && c.kind == P2G_CMD_HP && c.value == 250);

    /* Negative parser checks */
    CHECK(!p2g_parse_cmd("mode -1", &c));
    CHECK(!p2g_parse_cmd("mode -0", &c));
    CHECK(!p2g_parse_cmd("loot -0", &c));
    CHECK(!p2g_parse_cmd("mode 3", &c));
    CHECK(!p2g_parse_cmd("mode abc", &c));
    CHECK(!p2g_parse_cmd("mode 1 extra", &c));
    CHECK(!p2g_parse_cmd("loot 2", &c));
    CHECK(!p2g_parse_cmd("ammo 99", &c));
    CHECK(!p2g_parse_cmd("ammo 301", &c));
    CHECK(!p2g_parse_cmd("ammo 999999999999999", &c));
    CHECK(!p2g_parse_cmd("hp 99", &c));
    CHECK(!p2g_parse_cmd("hp 251", &c));
    CHECK(!p2g_parse_cmd("status extra", &c));
    CHECK(!p2g_parse_cmd("bench 1", &c));
    CHECK(!p2g_parse_cmd("unknown 1", &c));

    /* p2guns.inc safe defaults (0/0/100/100) and command wrappers */
    p2g_init();
    CHECK(p2g_cfg_mode() == 0 && p2g_cfg_loot() == 0);
    CHECK(p2g_cfg_ammo_pct() == 100 && p2g_cfg_hp_pct() == 100);

    char out[256];
    p2g_command("mode 1", out, (int)sizeof out);
    CHECK(p2g_cfg_mode() == 1 && strstr(out, "compact") != NULL);
    p2g_command("loot 1", out, (int)sizeof out);
    CHECK(p2g_cfg_loot() == 1 && strstr(out, "equal") != NULL);
    p2g_command("ammo 150", out, (int)sizeof out);
    CHECK(p2g_cfg_ammo_pct() == 150 && strstr(out, "150%") != NULL);
    p2g_command("hp 130", out, (int)sizeof out);
    CHECK(p2g_cfg_hp_pct() == 130 && strstr(out, "130%") != NULL);
    p2g_command("ammo 999", out, (int)sizeof out);
    CHECK(p2g_cfg_ammo_pct() == 150 && strstr(out, "usage:") != NULL);

    /* Bench adapters via p2guns.inc */
    p2g_bench_inv_t inv = make_sample_inv();
    CHECK(p2g_bench_lock_req(0, 1000, &inv) == P2G_BOP_OK);
    CHECK(p2g_bench_equip_req(0, 1, 2, 1100) == P2G_BOP_OK);
    CHECK(p2g_bench_swap_req(0, 0, 1, 1150) == P2G_BOP_OK);
    p2g_command("bench", out, (int)sizeof out);
    CHECK(strstr(out, "dirty") != NULL && strstr(out, "holder 0") != NULL);
    CHECK(p2g_bench_commit_req(0, 1200, &inv) == P2G_BOP_OK);
    CHECK(inv.parts[0].weapon_idx == 2 && inv.parts[1].weapon_idx == 0);
    CHECK(p2g_bench_abort_req(0, &inv) == P2G_BOP_BAD_STATE);

    /* Re-init restores safe defaults 0/0/100/100 */
    p2g_init();
    CHECK(p2g_cfg_mode() == 0 && p2g_cfg_loot() == 0);
    CHECK(p2g_cfg_ammo_pct() == 100 && p2g_cfg_hp_pct() == 100);
}

static void test_weapon_bank_catalog(void)
{
    CHECK(p2gw_catalog_count() == 8u);
    CHECK(p2gw_catalog_at(8u) == NULL);
    CHECK(p2gw_lookup_by_wclass(P2G_WCLASS_SUPPORT) == NULL);
    CHECK(p2gw_lookup_by_wclass(99) == NULL);

    const p2gw_bank_t *hg = p2gw_lookup_by_wclass(P2G_WCLASS_HANDGUN);
    const p2gw_bank_t *sg = p2gw_lookup_by_wclass(P2G_WCLASS_SHOTGUN);
    const p2gw_bank_t *mp = p2gw_lookup_by_wclass(P2G_WCLASS_SMG);
    const p2gw_bank_t *ar = p2gw_lookup_by_wclass(P2G_WCLASS_RIFLE);
    const p2gw_bank_t *rf = p2gw_lookup_by_wclass(P2G_WCLASS_SNIPER);
    const p2gw_bank_t *mg = p2gw_lookup_by_wclass(P2G_WCLASS_MAGNUM);
    const p2gw_bank_t *bg = p2gw_lookup_by_wclass(P2GW_WCLASS_EXTRA_BOWGUN);
    const p2gw_bank_t *rl = p2gw_lookup_by_wclass(P2GW_WCLASS_EXTRA_LAUNCHER);
    CHECK(hg && !strcmp(hg->arc_name, "uWp0100.arc") && !strcmp(hg->stand_lmt, "pl2000HgA") && hg->stand_pop == 45 && !hg->crouch_lmt);
    CHECK(sg && !strcmp(sg->arc_name, "uWp0200.arc") && !strcmp(sg->stand_lmt, "pl2000SgA") && sg->stand_pop == 50 && sg->crouch_pop == 34);
    CHECK(mp && !strcmp(mp->arc_name, "uWp0300.arc") && !strcmp(mp->stand_lmt, "pl2000MpA") && mp->stand_pop == 49 && mp->crouch_pop == 20);
    CHECK(ar && !strcmp(ar->arc_name, "uWp0400.arc") && !strcmp(ar->stand_lmt, "pl2000ArA") && ar->stand_pop == 50 && ar->crouch_pop == 34);
    CHECK(rf && !strcmp(rf->arc_name, "uWp0500.arc") && !strcmp(rf->stand_lmt, "pl2000RfA") && rf->stand_pop == 51 && rf->crouch_pop == 35);
    CHECK(mg && !strcmp(mg->arc_name, "uWp0600.arc") && !strcmp(mg->stand_lmt, "pl2000MgA") && mg->stand_pop == 46 && mg->crouch_pop == 31);
    CHECK(bg && !strcmp(bg->arc_name, "uWp0710.arc") && !strcmp(bg->stand_lmt, "pl2000BgA") && bg->stand_pop == 47 && bg->crouch_pop == 31);
    CHECK(rl && !strcmp(rl->arc_name, "uWp1100.arc") && !strcmp(rl->stand_lmt, "pl2000RlA") && rl->stand_pop == 51 && !rl->wp_model_lmt);

    /* Per-character pl2000WhA/WrA availability (verified in f1_arc_lmt_deepdive.md) */
    CHECK(p2gw_char_has_wh_wr(P2G_CHAR_CLAIRE) == 1 && p2gw_char_needs_raid_override(P2G_CHAR_CLAIRE) == 0);
    CHECK(p2gw_char_has_wh_wr(P2G_CHAR_MOIRA) == 1 && p2gw_char_needs_raid_override(P2G_CHAR_MOIRA) == 0);
    CHECK(p2gw_char_has_wh_wr(P2G_CHAR_BARRY) == 1 && p2gw_char_needs_raid_override(P2G_CHAR_BARRY) == 0);
    CHECK(p2gw_char_has_wh_wr(P2G_CHAR_NATALIA) == 0 && p2gw_char_needs_raid_override(P2G_CHAR_NATALIA) == 1);
    CHECK(p2gw_char_has_wh_wr(9) == 0 && p2gw_char_needs_raid_override(9) == -1);
    CHECK(p2gw_char_bank_info(P2G_CHAR_BARRY)->own_aca_pop == 28);
    CHECK(p2gw_char_bank_info(P2G_CHAR_CLAIRE)->own_aca_pop == 18);
    CHECK(p2gw_char_bank_info(P2G_CHAR_MOIRA)->own_aca_pop == 30);
    CHECK(p2gw_char_bank_info(P2G_CHAR_NATALIA)->own_aca_pop == 118);

    /* Policy + bank lookup composition */
    CHECK(!p2gw_can_use_campaign_bank(P2G_MODE_OFF, P2G_CHAR_MOIRA, P2G_WCLASS_HANDGUN));
    CHECK(p2gw_can_use_campaign_bank(P2G_MODE_COMPACT, P2G_CHAR_MOIRA, P2G_WCLASS_SHOTGUN));
    CHECK(p2gw_can_use_campaign_bank(P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_SMG));
    CHECK(!p2gw_can_use_campaign_bank(P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_SHOTGUN));
    CHECK(p2gw_can_use_campaign_bank(P2G_MODE_FULL, P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM));
    CHECK(!p2gw_can_use_campaign_bank(P2G_MODE_FULL, P2G_CHAR_MOIRA, P2G_WCLASS_SUPPORT));
}

static void test_f3_f4_hooks(void)
{
    static const uint8_t ok_bytes[7] = {0x8B, 0x43, 0x0C, 0x33, 0xFF, 0x85, 0xC0};
    static const uint8_t bad_bytes[7] = {0x8B, 0x43, 0x0C, 0xE8, 0x00, 0x00, 0x00};
    static const uint8_t pro_bytes[7] = {0x53, 0x57, 0x8B, 0xD9, 0xE8, 0xF7, 0x00};

    /* F3 planner: Moira native vs Natalia needs_raid_override; rollback on mode 0 */
    p2g_f3_state_t f3;
    p2g_f3_init(&f3);
    CHECK(f3.state == P2G_F3_IDLE && f3.slot4_preserved == 1 && !strcmp(f3.bank_arc, "none"));
    CHECK(p2g_f3_plan(&f3, P2G_MODE_COMPACT, P2G_CHAR_MOIRA, P2G_WCLASS_SHOTGUN));
    CHECK(f3.state == P2G_F3_PLANNED && f3.needs_raid_override == 0 && f3.slot4_preserved == 1);
    CHECK(!strcmp(f3.bank_arc, "uWp0200.arc") && !strcmp(f3.bank_lmt, "pl2000SgA"));
    CHECK(p2g_f3_plan(&f3, P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN));
    CHECK(f3.state == P2G_F3_NEEDS_RAID && f3.needs_raid_override == 1 && f3.slot4_preserved == 1);
    CHECK(!strcmp(f3.bank_arc, "uWp0100.arc") && !strcmp(f3.bank_lmt, "pl2000HgA"));
    CHECK(!p2g_f3_plan(&f3, P2G_MODE_COMPACT, P2G_CHAR_NATALIA, P2G_WCLASS_SHOTGUN));
    CHECK(f3.state == P2G_F3_IDLE && f3.slot4_preserved == 1);
    CHECK(p2g_f3_plan(&f3, P2G_MODE_FULL, P2G_CHAR_NATALIA, P2G_WCLASS_MAGNUM));
    CHECK(f3.state == P2G_F3_NEEDS_RAID && !strcmp(f3.bank_arc, "uWp0600.arc"));
    CHECK(p2g_f3_plan(&f3, P2G_MODE_OFF, P2G_CHAR_NATALIA, P2G_WCLASS_HANDGUN));
    CHECK(f3.state == P2G_F3_IDLE && f3.needs_raid_override == 0 && f3.slot4_preserved == 1 && !strcmp(f3.bank_arc, "none"));

    /* F4 anchor verification: strictly 0x7FF919 exact bytes, never 0x7FF910 */
    p2g_f4_state_t f4;
    p2g_f4_init(&f4);
    CHECK(f4.bench_hook == 0 && f4.dry_run == 1 && f4.anchor_addr == 0x7FF919u);
    CHECK(!p2g_f4_verify_anchor(ok_bytes, 7, 0x7FF910u));
    CHECK(!p2g_f4_verify_anchor(pro_bytes, 7, 0x7FF910u));
    CHECK(!p2g_f4_verify_anchor(bad_bytes, 7, 0x7FF919u));
    CHECK(!p2g_f4_verify_anchor(ok_bytes, 6, 0x7FF919u));
    CHECK(p2g_f4_verify_anchor(ok_bytes, 7, 0x7FF919u));
    CHECK(!p2g_f4_arm(&f4, 1, bad_bytes, 7, 0x7FF919u));
    CHECK(f4.bench_hook == 0 && f4.sig_ok == 0 && f4.sig_mismatch == 1);
    CHECK(p2g_f4_arm(&f4, 1, ok_bytes, 7, 0x7FF919u));
    CHECK(f4.bench_hook == 1 && f4.dry_run == 1 && f4.sig_ok == 1);
    CHECK(p2g_f4_arm(&f4, 0, NULL, 0, 0));
    CHECK(f4.bench_hook == 0 && f4.dry_run == 1);

    /* F4 scaling preview int64_t safety */
    p2g_f4_scale_t sc;
    CHECK(p2g_f4_scale_preview(2000000000, 300, 250, P2G_LOOT_EQUAL, &sc));
    CHECK(sc.ammo_scaled == 2147483647 && sc.hp_scaled == 2147483647 && sc.stack_limit == 999);
    CHECK(!p2g_f4_scale_preview(-1, 150, 150, P2G_LOOT_SHARED, &sc));

    /* Console integration via p2guns.inc: f3, f4, arm, scale, bench lock/commit/abort */
    char out[256];
    p2g_init();
    p2g_command("f3", out, (int)sizeof out);
    CHECK(strstr(out, "state idle") != NULL && strstr(out, "slot4_preserved 1") != NULL);
    p2g_command("mode 1", out, (int)sizeof out);
    p2g_command("f3", out, (int)sizeof out);
    CHECK(strstr(out, "uWp0100.arc/pl2000HgA") != NULL && strstr(out, "needs_raid_override 0") != NULL);
    p2g_command("mode 0", out, (int)sizeof out);
    p2g_command("f3", out, (int)sizeof out);
    CHECK(strstr(out, "state idle") != NULL && strstr(out, "bank none/none") != NULL);
    p2g_command("f4", out, (int)sizeof out);
    CHECK(strstr(out, "bench_hook 0") != NULL && strstr(out, "0x007ff919") != NULL);
    p2g_command("arm 1", out, (int)sizeof out);
    CHECK(strstr(out, "rejected") != NULL && strstr(out, "bench_hook 0") != NULL);
    p2g_command("ammo 200", out, (int)sizeof out);
    p2g_command("scale 50", out, (int)sizeof out);
    CHECK(strstr(out, "ammo_scaled 100") != NULL && strstr(out, "stack_limit 100") != NULL);
    p2g_command("bench lock 0", out, (int)sizeof out);
    CHECK(strstr(out, "-> ok") != NULL && strstr(out, "holder 0") != NULL);
    p2g_command("bench lock 1", out, (int)sizeof out);
    CHECK(strstr(out, "-> busy") != NULL);
    p2g_command("bench abort 0", out, (int)sizeof out);
    CHECK(strstr(out, "-> ok") != NULL && strstr(out, "last aborted") != NULL);
    p2g_command("bench lock 1", out, (int)sizeof out);
    p2g_command("bench commit 1", out, (int)sizeof out);
    CHECK(strstr(out, "-> ok") != NULL && strstr(out, "last committed") != NULL);
    p2g_command("bench lock 9", out, (int)sizeof out);
    CHECK(strstr(out, "usage:") != NULL);
    p2g_init();
}

int main(void)
{
    test_weapon_policy_and_scaling();
    test_progression();
    test_bench_lock_and_tx();
    test_parser_and_inc();
    test_weapon_bank_catalog();
    test_f3_f4_hooks();
    printf("p2guns: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
