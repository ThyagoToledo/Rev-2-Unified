/* The queue of the world events (native/evq.h). */
#include <stdio.h>
#include "../native/evq.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)
static evq_t q;

int main(void)
{
    cp_event e;
    memset(&e, 0, sizeof e);
    CHECK(!evq_get(&q, &e));
    q.w = q.r = 0xFFFFFFC0u;   /* across the wrap of the counters */
    for (int i = 0; i < 300; i++) e.eseq = (uint16_t)i, evq_put(&q, &e);
    int n = 0, right = 1;
    while (evq_get(&q, &e)) right &= e.eseq == n, n++;
    CHECK(n == 300 && right);
    CHECK(q.lost == 0 && q.most == 300);
    for (unsigned i = 0; i < EVQ_CAP + 5; i++) e.eseq = (uint16_t)i, evq_put(&q, &e);
    CHECK(q.lost == 5 && evq_get(&q, &e) && e.eseq == 5);
    printf("test_evq: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
