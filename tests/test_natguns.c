/* test_natguns.c: Natalia's campaign firearms (native/natguns_logic.h).
 * -DNG_MODEL_BEFORE_ARMED (0.4.3: only Moira), -DNG_MODEL_BEFORE_KEEP (the stock bonus answer: 0x102 is taken away) and
 * -DNG_MODEL_BEFORE_KEY2 (the second weapon key is only the brick) must fail. */
#include <stdio.h>
#include <string.h>
#include "../native/natguns_logic.h"

static int g_fail, g_ok;
#define CHECK(c) do { if (c) g_ok++; else g_fail++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static void test_pair(void)
{
    CHECK(ng_support_of(NG_CHAR_BARRY, NG_CHAR_NATALIA) == 1 && ng_support_of(NG_CHAR_NATALIA, NG_CHAR_BARRY) == 0);
    CHECK(ng_support_of(MG_CHAR_CLAIRE, MG_CHAR_MOIRA) == 1 && ng_support_of(MG_CHAR_MOIRA, MG_CHAR_CLAIRE) == 0);   /* unchanged */
    CHECK(ng_support_of(MG_CHAR_CLAIRE, NG_CHAR_NATALIA) == -1 && ng_support_of(NG_CHAR_BARRY, MG_CHAR_MOIRA) == -1);
    CHECK(ng_support_of(NG_CHAR_NATALIA, 0) == -1 && ng_support_of(NG_CHAR_NATALIA, NG_CHAR_NATALIA) == -1);
    CHECK(ng_armed_char(NG_CHAR_NATALIA) && ng_armed_char(MG_CHAR_MOIRA) && !ng_armed_char(NG_CHAR_BARRY) && !ng_armed_char(MG_CHAR_CLAIRE));
}

static void test_items(void)
{
    CHECK(ng_item_for(NG_CHAR_NATALIA, 0x105) == NG_PISTOL && ng_item_for(NG_CHAR_NATALIA, 0x174) == NG_PISTOL);
    CHECK(ng_item_for(NG_CHAR_NATALIA, 0x10C) == 0x10C && ng_item_for(NG_CHAR_NATALIA, 0) == 0);
    CHECK(ng_item_for(MG_CHAR_MOIRA, 0x105) == 0x105);
    CHECK(mg_category(NG_PISTOL) == MG_CAT_HANDGUN);   /* seen as her handgun: the grant does not repeat */
    CHECK(!ng_wants_ammo(NG_PISTOL) && ng_wants_ammo(0x10C));
}

static void test_bonus(void)
{
    CHECK(ng_bonus(0, NG_BONUS_PISTOL, 1));
    CHECK(!ng_bonus(0, NG_BONUS_PISTOL, 0));      /* switched off: the game takes the pistol back by itself */
    CHECK(ng_bonus(1, NG_BONUS_PISTOL, 0));       /* really unlocked in the save */
    for (unsigned bit = 0; bit < 8; bit++) if (bit != NG_BONUS_PISTOL) CHECK(!ng_bonus(0, bit, 1));
}

static void test_key2(void)
{
    CHECK(ng_key2_gun(1, 0, 1));    /* first press: the gun */
    CHECK(!ng_key2_gun(1, 1, 1));   /* again: the brick */
    CHECK(ng_key2_gun(1, 1, 0));
    CHECK(!ng_key2_gun(0, 0, 1) && !ng_key2_gun(0, 0, 0));   /* no gun there: the game's own brick */
}

static void test_rest(void)
{
    CHECK(ng_keeps_gun(MG_CHAR_MOIRA) && !ng_keeps_gun(NG_CHAR_NATALIA));
    CHECK(ng_bank_due(0x10C, 0x12FEAAC, 0x12FEAAC, 0, 0x2000));
    CHECK(!ng_bank_due(NG_PISTOL, 0x12FEAAC, 0x12FEAAC, 0, 0x2000) && !ng_bank_due(0, 0x12FEAAC, 0x12FEAAC, 0, 0x2000));
    CHECK(!ng_bank_due(0x10C, 0x12FEAAC, 0x12FEAAC, 0x1000, 0x2000) && !ng_bank_due(0x10C, 0x12FEAAC, 0x12FEAAC, 0, 0));
    CHECK(!ng_bank_due(0x10C, 0, 0, 0, 0x2000) && !ng_bank_due(0x10C, 0x12FEAAC, 5, 0, 0x2000));
}

int main(void)
{
    test_pair(), test_items(), test_bonus(), test_key2(), test_rest();
    printf("natguns: %d ok, %d failed\n", g_ok, g_fail);
    return g_fail != 0;
}
