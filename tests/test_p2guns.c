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
    CHECK(p2g_scale_enemy_hp(1000, 100) == 1000);
    CHECK(p2g_scale_enemy_hp(1000, 130) == 1300);
    CHECK(p2g_scale_enemy_hp(1000, 150) == 1500);
    CHECK(p2g_scale_enemy_hp(1000, 500) == 2500);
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

int main(void)
{
    test_weapon_policy_and_scaling();
    test_progression();
    test_bench_lock_and_tx();
    test_parser_and_inc();
    printf("p2guns: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
