/* test_moiraguns.c: the pure rules of Moira's campaign firearms (native/moiraguns_logic.h).
 * -DMG_MODEL_BEFORE_ARMED (today: she never gets a gun), -DMG_MODEL_BEFORE_LIGHT (0e06086: the flashlight in slot 1 was hidden),
 * -DMG_MODEL_BEFORE_CYCLE (0e06086: the toggle re-equipped the flashlight),
 * -DMG_MODEL_BEFORE_DIRECT (2d4e752: the toggle stepped through every gun), -DMG_MODEL_BEFORE_WHEEL (2d4e752: no weapon keys for her),
 * -DMG_MODEL_BEFORE_RESTORE (2d4e752: she came back with the flashlight), -DMG_MODEL_BEFORE_STARTER (2d4e752: a gun with no ammunition),
 * -DMG_MODEL_BEFORE_KEEP (b7cb884: the game put the flashlight back over a drawn gun) and
 * -DMG_MODEL_BEFORE_OFFLINE (0.4.0: nothing without a session) must fail. */
#include <stdio.h>
#include <string.h>
#include "../native/moiraguns_logic.h"

static int g_fail, g_ok;
#define CHECK(c) do { if (c) g_ok++; else g_fail++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static mg_inv_t inv(const uint32_t *ids, int n)
{
    mg_inv_t v;
    memset(&v, 0, sizeof v);
    v.free_slots = 4;
    for (int i = 0; i < n; i++) mg_inv_add(&v, ids[i]), v.free_slots -= mg_category(ids[i]) != 0;
    return v;
}

/* playtest 2026-12-29: Z puts her gun away and is kept from the game meanwhile */
static void test_zkey(void)
{
    CHECK(mg_light_key(1, 1, 1));
    CHECK(!mg_light_key(1, 0, 1));   /* the lantern in the hand: the game's own Z, no gun drawn */
    CHECK(!mg_light_key(0, 1, 1) && !mg_light_key(1, 1, 0));
    CHECK(mg_z_block(0, 1, 1, 0, 0, 0));
    CHECK(mg_z_block(1, 1, 0, 0, 0, 1));    /* the press that brought the lantern does not leak */
    CHECK(!mg_z_block(1, 1, 0, 0, 0, 0));   /* key up: released */
    CHECK(!mg_z_block(0, 1, 0, 0, 0, 1));
    CHECK(!mg_z_block(0, 1, 1, 1, 0, 0) && !mg_z_block(0, 1, 1, 0, 1, 0) && !mg_z_block(0, 0, 1, 0, 0, 1));
}

int main(void)
{
    test_zkey();
    static const uint32_t none[] = {0x14A}, pistol[] = {0x14A, 0x105}, two[] = {0x10C, 0x105}, infinite[] = {0x102};
    static const uint32_t moira_light[] = {0x155, 0x14D}, moira_pistol[] = {0x155, 0x106}, full[] = {0x105, 0x10C, 0x115, 0x11C};
    static const uint32_t magnum[] = {0x12C};
    mg_inv_t c0 = inv(none, 1), c1 = inv(pistol, 2), c2 = inv(two, 2), ci = inv(infinite, 1), cm = inv(magnum, 1);
    mg_inv_t m0 = inv(moira_light, 2), m1 = inv(moira_pistol, 2), mf = inv(full, 4);

    CHECK(mg_category(0x105) == MG_CAT_HANDGUN && mg_category(0x10C) == MG_CAT_SHOTGUN && mg_category(0x12C) == MG_CAT_MAGNUM);
    CHECK(!mg_category(0x101) && !mg_category(0x155) && !mg_category(0x14D) && !mg_category(0x145) && !mg_category(0x208) && !mg_category(0x136));
    CHECK(mg_next_grant(&c0, &m0, 0) == 0);                       /* nothing before Claire's pistol */
    CHECK(mg_next_grant(&c1, &m0, 0) == 0x105);                   /* her pistol arrives with Claire's */
    CHECK(mg_next_grant(&c1, &m1, 0) == 0);                       /* one per category: retry / reconnect never doubles it */
    CHECK(mg_next_grant(&c2, &m0, 0) == 0x105);                   /* handgun first */
    CHECK(mg_next_grant(&c2, &m1, 0) == 0x10C);                   /* then the next category */
    CHECK(mg_next_grant(&c2, &m1, 1u << MG_CAT_SHOTGUN) == 0);    /* a refused grant is not repeated */
    CHECK(mg_next_grant(&ci, &m0, 0) == 0x105);                   /* never an infinite gun */
    CHECK(mg_next_grant(&cm, &mf, 0) == 0);                       /* all four gun entries full: nothing (the game would drop a gun) */

    mg_pending_t p = {0, 0};
    CHECK(!mg_stable(&p, 0x105, 0, 1000) && !mg_stable(&p, 0x105, 0, 1000 + MG_STABLE_MS - 1));
    CHECK(mg_stable(&p, 0x105, 0, 1000 + MG_STABLE_MS));
    CHECK(!mg_stable(&p, 0x105, 0, 9000));                        /* and only once per wait */
    CHECK(!mg_stable(&p, 0x105, 1, 20000) && !mg_stable(&p, 0x105, 0, 20001));   /* a scene restarts the wait */

    /* slot 1 holds the flashlight in the base game: everyone sees it; a gun there only for the human who controls her */
    CHECK(mg_slot1_visible(1, 0) && mg_slot1_visible(0, 0));
    CHECK(mg_slot1_visible(1, 1) && !mg_slot1_visible(0, 1));
    static const uint32_t bag[] = {0x155, 0x14D, 0x10C, 0x105, 0x106, 0x105}, light_only[] = {0x155, 0x14D};
    CHECK(mg_toggle(bag, 6, 0, 0) == 0x105);                 /* the flashlight in slot 1 does not stop the draw */
    CHECK(mg_toggle(bag, 6, 0, 0x10C) == 0x10C);             /* the last gun used */
    CHECK(mg_toggle(bag, 6, 0x105, 0x105) == 0 && mg_toggle(bag, 6, 0x10C, 0x10C) == 0);   /* one press back to the light */
    CHECK(mg_toggle(bag, 6, 0, 0x12C) == 0x105);             /* the last one is gone: the first */
    CHECK(mg_toggle(light_only, 2, 0, 0) == 0);

    CHECK(mg_wheel_unlock(1, 1, 0));
    CHECK(!mg_wheel_unlock(0, 1, 0) && !mg_wheel_unlock(1, 0, 0) && !mg_wheel_unlock(1, 1, 1));

    CHECK(mg_remember(0, 0x105, 1) == 0x105 && mg_remember(0x105, 0x105, 0) == 0x105);
    CHECK(mg_remember(0x105, 0x105, 4) == 0 && mg_remember(0, 0x155, 1) == 0);
    CHECK(mg_restore(0, 0, 1, 0x105) == 0x105);
    CHECK(!mg_restore(0, 1, 1, 0x105) && !mg_restore(0, 0, 0, 0x105) && !mg_restore(1, 0, 1, 0x105) && !mg_restore(0, 0, 1, 0));

    unsigned count = 0;
    CHECK(mg_starter_ammo(&m0, MG_CAT_HANDGUN, 0, &count) == 0x201 && count == 15);
    CHECK(mg_starter_ammo(&m0, MG_CAT_SMG, 0, &count) == 0x20A && count == 30);
    CHECK(mg_starter_ammo(&m0, MG_CAT_RIFLE, 0, &count) == 0x203 && mg_starter_ammo(&m0, MG_CAT_SNIPER, 0, &count) == 0x204);
    CHECK(!mg_starter_ammo(&m1, MG_CAT_HANDGUN, 0, &count));   /* not her first gun of the category */
    CHECK(!mg_starter_ammo(&m0, MG_CAT_HANDGUN, 1, &count));   /* she already carries the ammunition */
    CHECK(!mg_starter_ammo(&m0, MG_CAT_NONE, 0, &count));
    CHECK(mg_keep_gun(1, 1, 1, 0));                          /* the game's light does not take a drawn gun back */
    CHECK(!mg_keep_gun(0, 1, 1, 0) && !mg_keep_gun(1, 0, 1, 0) && !mg_keep_gun(1, 1, 0, 0) && !mg_keep_gun(1, 1, 1, 1));
    CHECK(!mg_refusal(1, 0, 0, 0) && mg_refusal(0, 0, 0, 0) && mg_refusal(1, 1, 0, 0) && mg_refusal(1, 0, 1, 0) && mg_refusal(1, 0, 0, 1));


    CHECK(mg_may_run(1, 0, 0) && mg_may_run(1, 1, 1));            /* solo / split screen without a session */
    CHECK(!mg_may_run(1, 1, 0) && !mg_may_run(0, 0, 0) && !mg_may_run(0, 1, 1));
    CHECK(mg_allowed(0, 0, 1) && !mg_allowed(0, 0, 0) && mg_allowed(0, CP_SESS_NOGUNS, 2));                 /* alone: the own setting */
    CHECK(mg_allowed(1, 0x1F, 0) && !mg_allowed(1, CP_SESS_NOGUNS, 1) && !mg_allowed(1, 0xFF, 2));          /* in a session: the host's, on both PCs */
    CHECK(mg_off_restore(0, 1, 0, 0) && !mg_off_restore(1, 1, 0, 0) && !mg_off_restore(0, 0, 0, 0) && !mg_off_restore(0, 1, 1, 0) && !mg_off_restore(0, 1, 0, 1));
    CHECK(mg_moira_of(MG_CHAR_CLAIRE, MG_CHAR_MOIRA) == 1 && mg_moira_of(MG_CHAR_MOIRA, MG_CHAR_CLAIRE) == 0);
    CHECK(mg_moira_of(MG_CHAR_MOIRA, 0x18) == -1 && mg_moira_of(MG_CHAR_CLAIRE, MG_CHAR_CLAIRE) == -1);
    CHECK(mg_human(0) && !mg_human(1) && !mg_human(2));
    CHECK(mg_force_light(0, 1) && !mg_force_light(0, 0) && !mg_force_light(1, 1));
    CHECK(mg_keyboard_ok(0, 1) && mg_keyboard_ok(1, 0) && !mg_keyboard_ok(1, 1));
    printf("test_moiraguns: %d ok, %d failed\n", g_ok, g_fail);
    return g_fail ? 1 : 0;
}
