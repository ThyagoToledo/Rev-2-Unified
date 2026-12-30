/* The measured line about the connection (native/netstat_logic.h). */
#include "../native/netstat_logic.h"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

/* as steamnetworkingtypes.h declares them */
#pragma pack(push, 1)
typedef struct { int type, size; char data[128]; } ident_t;
typedef struct { uint8_t ip[16]; uint16_t port; } addr_t;
#pragma pack(pop)
#pragma pack(push, 8)
typedef struct {
    ident_t who;
    int64_t user;
    uint32_t listen;
    addr_t addr;
    uint16_t pad;
    uint32_t pop_remote, pop_relay;
    int state, reason;
    char debug[128], desc[128];
    int flags;
    uint32_t reserved[63];
} info_t;
typedef struct {
    int state, ping;
    float near_q, far_q, out_pk, out_b, in_pk, in_b;
    int rate, wait_u, wait_r, unacked;
    int64_t queue_us;
    uint32_t reserved[16];
} quick_t;
#pragma pack(pop)

int main(void)
{
    static union { info_t i; uint8_t b[1024]; } info;
    static union { quick_t q; uint8_t b[512]; } st;
    ns_link l;
    CHECK(sizeof(info_t) == 696 && sizeof(quick_t) == 120);
    st.q = (quick_t){.state = 3, .ping = 62, .near_q = 0.984f, .far_q = -1.0f, .wait_u = 10, .wait_r = 2000, .unacked = 300, .queue_us = 12500};
    info.i.state = 3, info.i.pop_relay = 0x677275;
    ns_from_steam(&l, 3, st.b, info.b);
    CHECK(l.ok && l.ping == 62 && l.near_pct == 98 && l.far_pct == -1 && l.wait_u == 10 && l.wait_r == 2000 && l.unacked == 300 && l.queue_ms == 12 && l.relay == 1);
    info.i.pop_relay = 0;
    ns_from_steam(&l, 3, st.b, info.b);
    CHECK(l.relay == 0);
    info.i.flags = 16;
    ns_from_steam(&l, 3, st.b, info.b);
    CHECK(l.relay == 1);
    info.i.state = 0;   /* another layout, or an answer without it */
    ns_from_steam(&l, 3, st.b, info.b);
    CHECK(l.ok && l.relay == -1);
    ns_from_steam(&l, 1, st.b, info.b);
    CHECK(!l.ok && l.ping == -1);
    ns_from_steam(&l, 0, st.b, info.b);
    CHECK(!l.ok);

    ns_gap g = {0};
    ns_arrived(&g, 1000), ns_arrived(&g, 1050), ns_arrived(&g, 1400), ns_arrived(&g, 1450);
    CHECK(g.n == 4 && g.worst == 350);

    ns_seq s = {0};
    CHECK(ns_skipped(&s, 40) == 0 && ns_skipped(&s, 41) == 0 && ns_skipped(&s, 44) == 2);
    s.last = 0xFFFF;
    CHECK(ns_skipped(&s, 0) == 0 && ns_skipped(&s, 1) == 0);

    char out[500];
    ns_count was = {100, 5, 0, 10, 0, 0}, is = {190, 15, 2, 14, 1, 0};
    info.i.state = 3;
    ns_from_steam(&l, 3, st.b, info.b), l.t = 9000;
    ns_line(out, sizeof out, "steam", 70, &l, &is, &was, &g, 10000, 5016);
    CHECK(!strcmp(out, "net: 5.0 s: steam, ping 62 ms, route relay, quality 98% here / ? there, waiting 10 + 2000 B (12 ms), unconfirmed 300 B; partner states 90, lost 10 (10%), late 2; events 4, skipped 1, "
                       "unreadable 0; enemy batches 4, longest silence 8550 ms"));
    memset(&g, 0, sizeof g);
    l.not_sent = 7;
    ns_line(out, sizeof out, "steam", 70, &l, &is, &was, &g, 10000, 5000);
    CHECK(strstr(out, "unreadable 0; not sent in time 7 in all"));
    ns_line(out, sizeof out, "enet", 70, &l, &is, &is, &g, 60000, 5000);   /* an old reading is not shown as new */
    CHECK(!strcmp(out, "net: 5.0 s: enet, ping 70 ms; partner states 0, lost 0 (0%), late 0; events 0, skipped 0, unreadable 0"));
    CHECK(ns_line(out, 40, "steam", 70, &l, &is, &was, &g, 10000, 5000) > 0 && strlen(out) == 39);
    printf("test_netstat: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
