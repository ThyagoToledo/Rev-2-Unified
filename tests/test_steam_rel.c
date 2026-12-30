/* Numbered and confirmed messages over the Steam pipe (native/steam_rel.h). */
#include <stdio.h>
#include "../native/steam_rel.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static int give(sr_t *to, const sr_msg *m) { return sr_in(to, m->wire, m->len); }
static int answer(sr_t *from, sr_t *to, uint32_t now, uint32_t fresh)
{
    uint8_t a[SR_ACK];
    sr_ack_write(from, a);
    return sr_ack_in(to, a, sizeof a, now, fresh);
}

int main(void)
{
    static sr_t a, b;
    const sr_msg *m[8];
    sr_start(&a, 77), sr_start(&b, 99);
    for (int i = 0; i < 4; i++) m[i] = sr_put(&a, 0, &i, 4, 1000);
    CHECK(a.n == 4 && a.bytes == 16 && m[3]->len == SR_HEAD + 4);
    CHECK(give(&b, m[0]) && !give(&b, m[0]));              /* once only */
    CHECK(!answer(&b, &a, 1010, 0) && a.n == 3);
    CHECK(!give(&b, m[2]) && b.ack_hole);                  /* 1 is missing: 2 waits for it */
    CHECK(!answer(&b, &a, 1020, 0));                       /* just sent: not at once */
    CHECK(!give(&b, m[3]) && answer(&b, &a, 1300, 0));
    CHECK(!give(&b, m[3]) && !answer(&b, &a, 1400, 0));    /* and not twice for one hole */
    CHECK(give(&b, m[1]) && give(&b, m[2]) && give(&b, m[3]));
    CHECK(!answer(&b, &a, 1500, 0) && a.n == 0 && !a.head && a.bytes == 0);

    int x = 5;
    sr_put(&a, 0, &x, 4, 2000);
    CHECK(!sr_late(&a, 2000 + SR_WAIT_MS - 1) && sr_late(&a, 2000 + SR_WAIT_MS));
    CHECK(!sr_late(&a, 2000 + 2 * SR_WAIT_MS) && sr_late(&a, 2000 + 3 * SR_WAIT_MS));

    /* the partner starts anew and knows nothing: the numbers begin again, nothing that waits is lost */
    static sr_t c;
    sr_start(&c, 55);
    CHECK(!give(&c, a.head) && answer(&c, &a, 9000, 78));
    CHECK(a.tx_id == 78 && a.head->seq == 0 && give(&c, a.head));
    CHECK(!answer(&c, &a, 9010, 0) && a.n == 0);

    /* an old confirmation, or one for what was never sent, changes nothing */
    sr_put(&a, 0, &x, 4, 9100);
    uint8_t bad[SR_ACK] = {'A'};
    uint32_t id = 77, next = 2;
    memcpy(bad + 1, &id, 4), memcpy(bad + 5, &next, 4);
    CHECK(!sr_ack_in(&a, bad, sizeof bad, 9200, 0) && a.n == 1);
    id = 78, next = 1000, memcpy(bad + 1, &id, 4), memcpy(bad + 5, &next, 4);
    CHECK(!sr_ack_in(&a, bad, sizeof bad, 9200, 0) && a.n == 1);
    CHECK(!sr_ack_in(&a, bad, 5, 9200, 0) && !sr_in(&c, bad, 5));

    unsigned k = 0;
    while (sr_put(&a, 0, &x, 4, 9300)) k++;
    CHECK(k == SR_MAX_MSGS - 1);
    sr_clear(&a), sr_clear(&b), sr_clear(&c);
    CHECK(!a.head && !a.n);
    printf("test_steam_rel: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
