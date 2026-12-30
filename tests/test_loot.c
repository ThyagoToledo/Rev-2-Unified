#include <stdio.h>
#include <string.h>
#include "../native/p2guns_logic.h"
#include "../native/loot_logic.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

typedef struct { unsigned calls, ammo; int full; } bag_t;
static int put(void *ctx, unsigned item, unsigned count)
{
    bag_t *b = ctx;
    (void)item;
    if (b->full) return 0;
    b->calls++, b->ammo += count;
    return 1;
}

static int share(unsigned item) { return !p2g_pickup_consumes_remote(1, p2g_classify_item(item)); }

int main(void)
{
    static lt_state_t s;
    unsigned char absent = 0;
    int consumed = 0;

    CHECK(lt_partner_pickup(1, share(0x201), 100) == LT_KEEP);
    lt_keep(&s, 100, 0, 8);
    for (int i = 0; i < 5; i++) consumed += lt_item_gone(&s, 100, 0, 8, &absent);
    CHECK(consumed == 0);   /* placed item kept after 3+ digests */
    absent = 0;
    CHECK(!lt_item_gone(&s, 100, 0, 9, &absent) && !lt_item_gone(&s, 100, 0, 9, &absent) && lt_item_gone(&s, 100, 0, 9, &absent));   /* the story's item still goes */

    CHECK(lt_partner_pickup(1, share(0x202), -1) == LT_GIVE);
    bag_t bag = {0, 0, 0};
    CHECK(lt_give(&s, 249, 0x202, 6, put, &bag) == LT_GAVE);
    CHECK(lt_give(&s, 249, 0x202, 6, put, &bag) == LT_DUP);
    CHECK(bag.calls == 1 && bag.ammo == 6);
    CHECK(lt_give(&s, 261, 0x202, 6, put, &bag) == LT_GAVE && bag.calls == 2);   /* a second box */

    bag.full = 1;
    CHECK(lt_give(&s, 270, 0x301, 1, put, &bag) == LT_REFUSED);
    bag.full = 0;
    CHECK(lt_give(&s, 270, 0x301, 1, put, &bag) == LT_GAVE);

    CHECK(lt_box_twin(1, 0, 1, 0));
    CHECK(!lt_box_twin(1, 0, 1, 1) && !lt_box_twin(1, -1, 1, 0) && !lt_box_twin(1, 0, 0, 0));
    s.twins = 1;
    CHECK(lt_give(&s, 300, 0x201, 3, put, &bag) == LT_TWIN && bag.calls == 3);
    CHECK(lt_give(&s, 301, 0x201, 3, put, &bag) == LT_GAVE);

    /* playtest 2026-12-29 23:51:02: the box of the partner breaks here too, each player takes the own drop, nobody gets a copy on top */
    CHECK(lt_box_drops_here(1, 1, 2, 0) && lt_box_drops_here(1, 1, 5, share(0x202)));
    CHECK(!lt_box_drops_here(1, 1, 5, share(0x405)) && !lt_box_drops_here(0, 1, 2, 1) && !lt_box_drops_here(1, 0, 2, 1));
    /* playtest 2026-12-30: these four boxes (+0x4528, +0x452C) gave the other player nothing; the drawn ones did */
    static const unsigned box[4][2] = {{0x301, 0xFFFFFFFFu}, {0x202, 0xFFFFFFFFu}, {0x203, 15}, {0x201, 0xFFFFFFFFu}};
    for (int i = 0; i < 4; i++) CHECK(lt_box_drops_here(1, 1, box[i][0], share(lt_box_item(box[i][0], box[i][1]))));
    CHECK(!lt_box_drops_here(1, 1, 0x10C, share(lt_box_item(0x10C, 0x201))) && !lt_box_drops_here(1, 1, 0x501, share(lt_box_item(0x501, 1))));   /* a gun or a key exists once */
    lt_made_note(&s, 100, 0, 1, 252);
    CHECK(lt_made_from(&s, 252) && lt_made_from(&s, 252)->a == 100 && lt_made_from(&s, 252)->c == 1 && !lt_made_from(&s, 253) && !lt_made_from(&s, 0));
    CHECK(!lt_made_own(&s, 100, 0, 2));   /* nothing dropped here: the copy is given as before */
    CHECK(lt_made_own(&s, 100, 0, 1) && !lt_made_own(&s, 100, 0, 1));
    lt_made_note(&s, 100, 0, 3, 0);
    CHECK(!lt_made_own(&s, 100, 0, 3));   /* the box was empty here */

    /* weapons, keys, files and unknown: as before; a drop without layout never touches another object */
    unsigned shared[] = {0x105, 0x014d, 0x405, 0x501, 0x801};
    for (int i = 0; i < 5; i++) CHECK(!share(shared[i]) && lt_partner_pickup(1, share(shared[i]), 100) == LT_CONSUME && lt_partner_pickup(1, share(shared[i]), -1) == LT_IGNORE);
    CHECK(share(0x145) && share(0x201) && share(0x301));
    CHECK(lt_partner_pickup(0, 1, -1) == LT_CONSUME && lt_partner_pickup(0, 1, 100) == LT_CONSUME);
    lt_reset(&s);
    CHECK(!lt_kept_has(&s, 100, 0, 8) && !lt_made_from(&s, 252));

    CHECK(lt_equal(1, 0, 0) && !lt_equal(1, LT_SESS_SHARED, 1) && lt_equal(1, 1u | 8u, 0));
    CHECK(!lt_equal(0, 0, 0) && lt_equal(0, LT_SESS_SHARED, 1));

    CHECK(lt_offline_copy(0, 1, 1, 1, 1, 0) && lt_offline_copy(0, 1, 1, 1, 0, 1));   /* ammo to Moira, a herb to Natalia */
    CHECK(!lt_offline_copy(1, 1, 1, 1, 1, 0));   /* the co-op has its own path */
    CHECK(!lt_offline_copy(0, 0, 1, 1, 1, 0) && !lt_offline_copy(0, 1, 0, 1, 1, 0) && !lt_offline_copy(0, 1, 1, 0, 0, 0));
    CHECK(!lt_offline_copy(0, 1, 1, 1, 1, 1));   /* no ammo for Natalia */

    char a[600], b[600];
    CHECK(lt_ini_migrate("; p2_guns=0..2\r\nname=x\r\np2_guns=0\r\nloot_mode=0\r\nammo_mult=150", a, sizeof a));
    CHECK(!strcmp(a, "; p2_guns=0..2\r\nname=x\r\nammo_mult=150\r\np2_guns=1\r\nloot_mode=1\r\nrev2cp_defaults=40\r\n"));
    CHECK(!lt_ini_migrate(a, b, sizeof b));
    CHECK(!lt_ini_migrate("loot_mode=0\r\np2_guns=0\r\nrev2cp_defaults=40\r\n", b, sizeof b));
    CHECK(!lt_ini_migrate("name=xxxxxxxxxxxxxxxxxxxxxxxx\r\n", b, 16));

    printf("test_loot: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
