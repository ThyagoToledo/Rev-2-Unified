/* The F10 panel's rules (native/panel_logic.h). Each -DPN_MODEL_BEFORE_* drops one rule and must fail. */
#include <stdio.h>
#include <string.h>
#include "../native/panel_logic.h"

static int g_fail, g_ok;
#define CHECK(c) do { if (c) g_ok++; else g_fail++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static const pn_item *item(unsigned id)
{
    for (int i = 0; i < PN_ITEMS; i++)
        if (pn_items[i].id == id) return &pn_items[i];
    return NULL;
}

static void test_refusals(void)
{
    const pn_item *pistol = item(0x105), *rocket = item(0x13A), *ammo = item(0x201), *herb = item(0x301), *bottle = item(0x147);
    CHECK(pn_refuse(pistol, PN_CLAIRE, 0, 0, 2) == PN_OK);
    CHECK(pn_refuse(pistol, PN_BARRY, 0, 0, 1) == PN_OK);
    CHECK(pn_refuse(pistol, PN_CLAIRE, 0, 0, 0) == PN_R_SLOTS);
    CHECK(pn_refuse(pistol, PN_CLAIRE, 0, 1, 2) == PN_R_OWNED);
    CHECK(pn_refuse(pistol, PN_NATALIA, 1, 0, 2) == PN_R_CHAR);
    CHECK(pn_refuse(ammo, PN_NATALIA, 1, 0, 2) == PN_R_CHAR);
    CHECK(pn_refuse(bottle, PN_NATALIA, 1, 0, 2) == PN_R_CHAR);
    CHECK(pn_refuse(herb, PN_NATALIA, 0, 0, 0) == PN_OK);
    CHECK(pn_refuse(pistol, PN_MOIRA, 0, 0, 2) == PN_R_P2GUNS);
    CHECK(pn_refuse(pistol, PN_MOIRA, 1, 0, 2) == PN_OK);
    CHECK(pn_refuse(rocket, PN_MOIRA, 2, 0, 2) == PN_R_CHAR);
    CHECK(pn_refuse(rocket, PN_CLAIRE, 0, 0, 2) == PN_OK);
    CHECK(pn_refuse(ammo, PN_CLAIRE, 0, 1, 0) == PN_OK);   /* stacks need no gun slot */
    CHECK(pn_refuse(herb, 0x99, 0, 0, 0) == PN_R_NO_TARGET);
}

static void test_targets_and_scope(void)
{
    unsigned chr[2] = {PN_CLAIRE, PN_MOIRA}, local[2] = {0, 0}, ai[2] = {0, 1}, remote[2] = {0, 2};
    int out[2] = {-1, -1};
    CHECK(pn_targets(chr, local, 0, -1, out) == 2 && out[0] == 0 && out[1] == 1);
    CHECK(pn_targets(chr, ai, 0, -1, out) == 2);
    CHECK(pn_targets(chr, remote, 1, 0, out) == 1 && out[0] == 0);
    CHECK(pn_targets(chr, local, 1, 1, out) == 1 && out[0] == 1);
    CHECK(pn_targets(chr, ai, 1, 0, out) == 1 && out[0] == 0);
    unsigned none[2] = {0, 0};
    CHECK(pn_targets(none, local, 0, -1, out) == 0);
    CHECK(pn_available(1, 0, 0) && !pn_available(1, 1, 0) && !pn_available(1, 0, 1) && !pn_available(0, 0, 0));
}

static void test_health_and_ammo(void)
{
    CHECK(pn_heal_value(400, 1000, 0) == 1000);
    CHECK(pn_heal_value(1000, 1000, 0) == -1);
    CHECK(pn_heal_value(0, 1000, 0) == -1);      /* dead stays dead */
    CHECK(pn_heal_value(1, 1000, 0x79) == -1);   /* the dying chain */
    CHECK(pn_heal_value(1, 1000, 0x7D) == -1);
    CHECK(pn_refill_value(0x105, 2, 9) == 9);
    CHECK(pn_refill_value(0x201, 1, 45) == 45);
    CHECK(pn_refill_value(0x105, 9, 9) == -1);
    CHECK(pn_refill_value(0x301, 1, 3) == -1);    /* herbs are not ammo */
    CHECK(pn_refill_value(0x801, 1, 5) == -1);
    CHECK(pn_refill_value(0x155, 10, 99) == -1);  /* the flashlight's battery */
    CHECK(pn_refill_value(0x13B, 0, 1) == -1);    /* keeps no count */
    CHECK(pn_refill_value(0x105, 1, 0) == -1);
    CHECK(pn_refill_value(0x105, -1, 9) == -1);
}

static void test_input(void)
{
    pn_input_t in = {0};
    CHECK(pn_input_step(&in, PN_B_TOGGLE, 0, 0) == 0 && !in.open);   /* a cutscene, Raid, the menus */
    pn_input_step(&in, 0, 1, 10);
    CHECK(pn_input_step(&in, PN_B_TOGGLE | PN_B_DOWN, 1, 20) == 0 && in.open && pn_input_swallow(&in));
    CHECK(pn_input_step(&in, PN_B_TOGGLE | PN_B_DOWN | PN_B_OK, 1, 30) == 0);   /* nothing is heard until the opening keys are up */
    CHECK(pn_input_step(&in, 0, 1, 40) == 0);
    CHECK(pn_input_step(&in, PN_B_DOWN, 1, 50) == PN_B_DOWN);
    CHECK(pn_input_step(&in, PN_B_DOWN, 1, 100) == 0);
    CHECK(pn_input_step(&in, PN_B_DOWN, 1, 500) == PN_B_DOWN);       /* held: repeats */
    CHECK(pn_input_step(&in, 0, 1, 600) == 0);
    CHECK(pn_input_step(&in, PN_B_BACK, 1, 700) == PN_B_BACK);
    pn_input_close(&in);
    CHECK(pn_input_swallow(&in));                                    /* B is still down: the game must not see it */
    pn_input_step(&in, PN_B_BACK, 1, 710);
    CHECK(pn_input_swallow(&in));
    pn_input_step(&in, 0, 1, 720);
    CHECK(!pn_input_swallow(&in));
}

static void test_menu(void)
{
    pn_menu_t m = {0};
    const pn_item *it = NULL;
    for (int i = 0; i < PN_ROW_GUN; i++) pn_menu_step(&m, PN_B_DOWN, &it);
    CHECK(pn_menu_step(&m, PN_B_OK, &it) == PN_A_NONE && m.page == PN_PAGE_GUN && m.sel == 0);
    CHECK(pn_menu_step(&m, PN_B_OK, &it) == PN_A_GIVE && it && it->id == 0x105);
    CHECK(pn_menu_step(&m, PN_B_RIGHT, &it) == PN_A_TARGET_NEXT && m.page == PN_PAGE_GUN);
    CHECK(pn_menu_step(&m, PN_B_UP, &it) == PN_A_NONE && m.sel == pn_page_rows(PN_PAGE_GUN) - 1 && m.sel >= m.top && m.sel < m.top + PN_VISIBLE);
    CHECK(pn_menu_step(&m, PN_B_BACK, &it) == PN_A_NONE && m.page == PN_PAGE_MAIN && m.sel == PN_ROW_GUN);
    CHECK(pn_menu_step(&m, PN_B_BACK, &it) == PN_A_CLOSE);
    CHECK(pn_menu_step(&m, PN_B_TOGGLE, &it) == PN_A_CLOSE);
    for (int page = PN_PAGE_GUN; page <= PN_PAGE_MAT; page++) CHECK(pn_page_rows(page) > 0);
    for (int i = 0; i < PN_ITEMS; i++) {
        CHECK(pn_items[i].kind != PN_GUN || (pn_items[i].arc && pn_uses_gun_slot(pn_items[i].id)));
        CHECK(pn_items[i].id != 0x102 && (pn_items[i].id >> 8) != 5 && (pn_items[i].id >> 8) != 4);   /* no Natalia-only gun, no key items */
    }
    CHECK(pn_item_key(0x105) == 0x07010500u);
}

static void test_settings(void)
{
    char n[8];
    CHECK(pn_key_parse("", PN_VK_DEFAULT) == PN_VK_DEFAULT && pn_key_parse("F10", 0) == 0x79 && pn_key_parse("F7", 0) == 0x76 && pn_key_parse("off", PN_VK_HELP) == 0 && pn_key_parse("k", 0) == 'K');
    CHECK(pn_key_parse("F9", PN_VK_DEFAULT) == PN_VK_DEFAULT && pn_key_parse("F8", PN_VK_DEFAULT) == PN_VK_DEFAULT && pn_key_parse("banana", PN_VK_HELP) == PN_VK_HELP);
    CHECK(pn_key_parse("F11", PN_VK_DEFAULT) == PN_VK_SKILLS);
    pn_key_name(0x79, n, sizeof n);
    CHECK(!strcmp(n, "F10"));
    CHECK(pn_pad_parse("") == PN_PAD_DEFAULT && pn_pad_parse("0") == 0 && pn_pad_parse("0x0021") == 0x21 && pn_pad_parse("x") == PN_PAD_DEFAULT);
}

int main(void)
{
    test_refusals();
    test_targets_and_scope();
    test_health_and_ammo();
    test_input();
    test_menu();
    test_settings();
    printf("panel: %d checks ok, %d failed\n", g_ok, g_fail);
    return g_fail != 0;
}
