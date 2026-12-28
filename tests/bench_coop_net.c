/*
 * bench_coop_net.c: stress test and microbenchmark for coop_net.c's inbox free-list
 * pool (CN_IN_POOL_MAX = 384) and O(1) tail eviction path under bursts of 2000+
 * unreliable CP_CH_STATE packets.
 *
 * Uses only the public coop_net.h API (real "sim" backend + a lightweight "burst"
 * cn_ops backend via cn_register_backend to measure inbox/pool churn without
 * sim_enqueue's O(N^2) sorted insertion dominating timings).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "../native/coop_net.h"
#include "../native/coop_proto.h"

enum {
    INBOX_UNREL_CAP = 256,
    IN_POOL_CAP_DOC = 384,
    SIM_BURST_PACKETS = 2500,
    SIM_MIXED_CTRL = 500,
    SIM_MIXED_STATE = 2500,
    WAVE_COUNT = 10,
    WAVE_BURST = 500,
    WAVE_DRAIN = 100,
    BENCH_PACKETS = 20000,
    BENCH_ROUNDS = 5,
    BENCH_MIXED_CTRL = 500,
    BENCH_MIXED_STATE = 10000,
    CTRL_TAG_BYTES = 8
};

static int g_checks, g_fails;
#define CHECK(cond, ...)                                                       \
    do {                                                                       \
        g_checks++;                                                            \
        if (!(cond)) {                                                         \
            g_fails++;                                                         \
            printf("FAIL line %d: ", __LINE__);                                \
            printf(__VA_ARGS__);                                               \
            printf("\n");                                                      \
        }                                                                      \
    } while (0)

static double now_us(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER t;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000000.0 / (double)freq.QuadPart;
}

static size_t encode_state_pkt(uint8_t *buf, size_t cap, uint8_t pid, uint8_t epoch, uint16_t seq)
{
    cp_msg m;
    memset(&m, 0, sizeof m);
    m.type = CP_STATE;
    m.u.state.pid = pid, m.u.state.epoch = epoch, m.u.state.seq = seq;
    m.u.state.t_ms = (uint32_t)seq * 16u;
    m.u.state.hp = 1000, m.u.state.hpmax = 1000, m.u.state.action = 3;
    return cp_encode(&m, buf, cap);
}

static void encode_ctrl_pkt(uint8_t buf[CTRL_TAG_BYTES], uint32_t idx)
{
    buf[0] = (uint8_t)CP_EVENT, buf[1] = buf[2] = buf[3] = 0;
    buf[4] = (uint8_t)(idx & 0xFFu), buf[5] = (uint8_t)((idx >> 8) & 0xFFu);
    buf[6] = (uint8_t)((idx >> 16) & 0xFFu), buf[7] = (uint8_t)((idx >> 24) & 0xFFu);
}

static uint32_t decode_ctrl_idx(const uint8_t *buf, size_t len)
{
    if (len < CTRL_TAG_BYTES) return UINT32_MAX;
    return (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) | ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
}

typedef struct {
    int connects, ctrl_drained, state_drained, seq_order_ok, ctrl_order_ok;
    uint16_t first_state_seq, last_state_seq;
} drain_report;

static void drain_all(cn_t *ep, drain_report *rep, uint32_t *ctrl_cursor)
{
    memset(rep, 0, sizeof *rep);
    rep->seq_order_ok = rep->ctrl_order_ok = 1;
    cn_event ev;
    while (cn_recv(ep, &ev)) {
        if (ev.type == CN_EV_CONNECT) {
            rep->connects++;
        } else if (ev.type == CN_EV_RECEIVE && ev.channel == CP_CH_CONTROL) {
            if (ctrl_cursor) {
                if (decode_ctrl_idx(ev.data, ev.len) != *ctrl_cursor) rep->ctrl_order_ok = 0;
                (*ctrl_cursor)++;
            }
            rep->ctrl_drained++;
        } else if (ev.type == CN_EV_RECEIVE && ev.channel == CP_CH_STATE) {
            cp_msg m;
            if (cp_decode(ev.data, ev.len, &m) && m.type == CP_STATE) {
                if (rep->state_drained == 0) rep->first_state_seq = m.u.state.seq;
                else if ((uint16_t)(m.u.state.seq - rep->last_state_seq) != 1u) rep->seq_order_ok = 0;
                rep->last_state_seq = m.u.state.seq;
            } else {
                rep->seq_order_ok = 0;
            }
            rep->state_drained++;
        }
        cn_event_free(&ev);
    }
}

static int open_sim_pair(int port, cn_t **out_h, cn_t **out_c)
{
    cn_sim_params p;
    memset(&p, 0, sizeof p);
    p.seed = 42;
    cn_sim_set(&p);
    cn_sim_set_time(10000);
    cn_t *h = cn_new(), *c = cn_new();
    char err[128] = "", target[32];
    snprintf(target, sizeof target, "sim:%d", port);
    int ok = h && c && cn_host(h, "sim", port, 1, 0, err, sizeof err) && cn_join(c, "sim", target, 0, err, sizeof err);
    CHECK(ok, "sim pair port %d failed: %s", port, err);
    cn_pump(h);
    cn_pump(c);
    drain_report d0;
    drain_all(c, &d0, NULL);
    CHECK(d0.connects == 1, "sim connect event on port %d", port);
    *out_h = h, *out_c = c;
    return ok;
}

/* ---------------------------------------------------------------- sim backend tests */
static void test_sim_pure_burst(void)
{
    cn_t *h = NULL, *c = NULL;
    if (!open_sim_pair(101, &h, &c)) return;

    uint8_t pkt[CP_MAX_PACKET];
    int send_ok = 0;
    double t0 = now_us();
    for (int i = 1; i <= SIM_BURST_PACKETS; i++)
        send_ok += cn_send(h, 1, CP_CH_STATE, 0, pkt, encode_state_pkt(pkt, sizeof pkt, 0, 1, (uint16_t)i));
    cn_pump(h);
    cn_pump(c);
    double t_push = now_us();

    cn_stats st;
    cn_get_stats(c, &st);
    drain_report rep;
    drain_all(c, &rep, NULL);
    double t_done = now_us();

    uint32_t exp_want = (uint32_t)(SIM_BURST_PACKETS - INBOX_UNREL_CAP);
    uint32_t taken = cn_take_expired_states(c, 0, 1, 100000u);
    CHECK(send_ok == SIM_BURST_PACKETS, "sim sent %d/%d", send_ok, SIM_BURST_PACKETS);
    CHECK(st.pk_in[CP_CH_STATE] == (uint32_t)SIM_BURST_PACKETS, "sim pk_in=%u", st.pk_in[CP_CH_STATE]);
    CHECK(rep.state_drained == INBOX_UNREL_CAP, "sim drained=%d", rep.state_drained);
    CHECK(st.expired == exp_want && st.expired_state == exp_want && taken == exp_want,
          "sim expired=%u state=%u taken=%u want=%u", st.expired, st.expired_state, taken, exp_want);
    CHECK(st.expired + (uint32_t)rep.state_drained == (uint32_t)SIM_BURST_PACKETS, "sim conservation failed");
    CHECK(rep.seq_order_ok && rep.first_state_seq == exp_want + 1u && rep.last_state_seq == SIM_BURST_PACKETS,
          "sim seq range %u..%u ok=%d", rep.first_state_seq, rep.last_state_seq, rep.seq_order_ok);

    printf("[sim-burst] sent=%d expired=%u drained=%d push=%.2fms drain=%.2fms\n",
           SIM_BURST_PACKETS, st.expired, rep.state_drained, (t_push - t0) / 1000.0, (t_done - t_push) / 1000.0);
    cn_free(c), cn_free(h);
}

static void test_sim_mixed_and_pool_overflow(void)
{
    /* Pins 500 control nodes ahead of 256 state nodes (756 live > CN_IN_POOL_MAX=384).
     * Each eviction scans past control nodes; final drain refills the 384-node pool and frees 372. */
    cn_t *h = NULL, *c = NULL;
    if (!open_sim_pair(102, &h, &c)) return;

    uint8_t ctrl[CTRL_TAG_BYTES], pkt[CP_MAX_PACKET];
    int ctrl_ok = 0, state_ok = 0;
    for (int i = 0; i < SIM_MIXED_CTRL; i++) {
        encode_ctrl_pkt(ctrl, (uint32_t)i);
        ctrl_ok += cn_send(h, 1, CP_CH_CONTROL, 1, ctrl, sizeof ctrl);
    }
    cn_pump(h);
    cn_pump(c);
    for (int i = 1; i <= SIM_MIXED_STATE; i++)
        state_ok += cn_send(h, 1, CP_CH_STATE, 0, pkt, encode_state_pkt(pkt, sizeof pkt, 0, 2, (uint16_t)i));
    cn_pump(h);
    cn_pump(c);

    cn_stats st;
    cn_get_stats(c, &st);
    uint32_t ctrl_cursor = 0;
    drain_report rep;
    drain_all(c, &rep, &ctrl_cursor);

    uint32_t exp_want = (uint32_t)(SIM_MIXED_STATE - INBOX_UNREL_CAP);
    CHECK(ctrl_ok == SIM_MIXED_CTRL && state_ok == SIM_MIXED_STATE, "sim mixed send counts");
    CHECK(rep.ctrl_drained == SIM_MIXED_CTRL && rep.ctrl_order_ok, "sim mixed ctrl=%d ok=%d", rep.ctrl_drained, rep.ctrl_order_ok);
    CHECK(rep.state_drained == INBOX_UNREL_CAP, "sim mixed state drained=%d", rep.state_drained);
    CHECK(st.expired == exp_want && st.expired_state == exp_want, "sim mixed expired=%u state=%u", st.expired, st.expired_state);
    CHECK(st.expired + (uint32_t)rep.state_drained == (uint32_t)SIM_MIXED_STATE, "sim mixed conservation failed");
    CHECK(rep.seq_order_ok && rep.first_state_seq == exp_want + 1u && rep.last_state_seq == SIM_MIXED_STATE, "sim mixed seq range");
    CHECK(cn_take_expired_states(c, 0, 1, 100000u) == 0u, "wrong epoch must return 0");
    CHECK(cn_take_expired_states(c, 0, 2, 100000u) == exp_want, "epoch 2 expired mismatch");

    printf("[sim-mixed] live_peak=%d (pool_cap=%d) ctrl=%d state_sent=%d expired=%u drained=%d\n",
           SIM_MIXED_CTRL + INBOX_UNREL_CAP, IN_POOL_CAP_DOC, rep.ctrl_drained, SIM_MIXED_STATE, st.expired, rep.state_drained);
    cn_free(c), cn_free(h);
}

static void test_sim_interleaved_waves(void)
{
    cn_t *h = NULL, *c = NULL;
    if (!open_sim_pair(103, &h, &c)) return;

    uint8_t pkt[CP_MAX_PACKET];
    uint32_t seq = 0, total_drained = 0, total_sent = 0;
    for (int w = 0; w < WAVE_COUNT; w++) {
        for (int i = 0; i < WAVE_BURST; i++) {
            seq++, total_sent++;
            cn_send(h, 1, CP_CH_STATE, 0, pkt, encode_state_pkt(pkt, sizeof pkt, 1, 3, (uint16_t)seq));
        }
        cn_pump(h);
        cn_pump(c);
        for (int i = 0; i < WAVE_DRAIN; i++) {
            cn_event ev;
            if (!cn_recv(c, &ev)) break;
            if (ev.type == CN_EV_RECEIVE && ev.channel == CP_CH_STATE) total_drained++;
            cn_event_free(&ev);
        }
    }
    drain_report rem;
    drain_all(c, &rem, NULL);
    total_drained += (uint32_t)rem.state_drained;

    cn_stats st;
    cn_get_stats(c, &st);
    CHECK(total_sent == (uint32_t)(WAVE_COUNT * WAVE_BURST), "wave sent");
    CHECK(st.expired + total_drained == total_sent, "wave conservation %u+%u!=%u", st.expired, total_drained, total_sent);
    CHECK(st.expired_state == st.expired && cn_take_expired_states(c, 1, 3, 100000u) == st.expired_state, "wave expired_state");

    /* Verify cn_stop returns leftover queued nodes to pool and cn_free releases cleanly. */
    for (int i = 0; i < 120; i++)
        cn_send(h, 1, CP_CH_STATE, 0, pkt, encode_state_pkt(pkt, sizeof pkt, 1, 3, (uint16_t)(++seq)));
    cn_pump(h);
    cn_pump(c);
    cn_stop(c), cn_stop(h);
    cn_free(c), cn_free(h);
}

/* ---------------------------------------------------------------- direct burst backend benchmark */
typedef struct {
    int connected, ctrl_left, state_left;
    uint32_t ctrl_seq;
    uint16_t state_seq;
    uint8_t state_tpl[CP_MAX_PACKET];
    size_t state_tpl_len;
} burst_st;

static burst_st g_burst;
static int burst_open(void **stp, int port, int max_peers, char *err, size_t esz) { (void)port; (void)max_peers; (void)err; (void)esz; *stp = &g_burst; return 1; }
static int burst_join(void **stp, const char *target, char *err, size_t esz) { (void)target; (void)err; (void)esz; *stp = &g_burst; return 1; }
static void burst_send(void *stp, int peer, int ch, int rel, const void *d, size_t l) { (void)stp; (void)peer; (void)ch; (void)rel; (void)d; (void)l; }
static void burst_disc(void *stp, int peer, int graceful) { (void)stp; (void)peer; (void)graceful; }
static int burst_rtt(void *stp, int peer) { (void)stp; (void)peer; return 0; }
static void burst_close(void *stp) { (void)stp; }

static int burst_service(void *stp, cn_event *out, int max)
{
    burst_st *b = (burst_st *)stp;
    int n = 0;
    if (!b->connected && n < max) {
        b->connected = 1;
        out[n++] = (cn_event){CN_EV_CONNECT, 1, 0, NULL, 0, 0};
    }
    while (n < max && b->ctrl_left > 0) {
        uint8_t *buf = (uint8_t *)malloc(CTRL_TAG_BYTES);
        if (!buf) break;
        encode_ctrl_pkt(buf, b->ctrl_seq++);
        out[n++] = (cn_event){CN_EV_RECEIVE, 1, CP_CH_CONTROL, buf, CTRL_TAG_BYTES, 0};
        b->ctrl_left--;
    }
    while (n < max && b->state_left > 0) {
        uint8_t *buf = (uint8_t *)malloc(b->state_tpl_len);
        if (!buf) break;
        memcpy(buf, b->state_tpl, b->state_tpl_len);
        uint16_t seq = ++b->state_seq;
        buf[2] = (uint8_t)(seq & 0xFFu), buf[3] = (uint8_t)((seq >> 8) & 0xFFu);
        out[n++] = (cn_event){CN_EV_RECEIVE, 1, CP_CH_STATE, buf, b->state_tpl_len, 0};
        b->state_left--;
    }
    return n;
}

static const cn_ops g_burst_ops = {"burst", burst_open, burst_join, burst_send, burst_service, burst_disc, burst_rtt, burst_close, NULL};

static void bench_direct_queue(void)
{
    CHECK(cn_register_backend(&g_burst_ops), "register burst backend");
    memset(&g_burst, 0, sizeof g_burst);
    g_burst.state_tpl_len = encode_state_pkt(g_burst.state_tpl, sizeof g_burst.state_tpl, 0, 1, 0);

    cn_t *c = cn_new();
    char err[128] = "";
    CHECK(cn_host(c, "burst", 0, 1, 0, err, sizeof err), "burst host: %s", err);
    cn_pump(c);
    drain_report d0;
    drain_all(c, &d0, NULL);
    CHECK(d0.connects == 1, "burst connect");

    uint32_t total_sent = 0, total_drained = 0;
    double best_ns = 1e18, warm_sum_ms = 0.0;
    for (int r = 0; r < BENCH_ROUNDS; r++) {
        g_burst.state_left = BENCH_PACKETS;
        double t0 = now_us();
        cn_pump(c);
        double t1 = now_us();
        drain_report rep;
        drain_all(c, &rep, NULL);
        double t2 = now_us();
        double pump_ms = (t1 - t0) / 1000.0, ns_per_pkt = (t1 - t0) * 1000.0 / (double)BENCH_PACKETS;
        if (ns_per_pkt < best_ns) best_ns = ns_per_pkt;
        if (r > 0) warm_sum_ms += pump_ms;
        total_sent += BENCH_PACKETS, total_drained += (uint32_t)rep.state_drained;
        CHECK(rep.state_drained == INBOX_UNREL_CAP && rep.seq_order_ok, "burst r%d drained=%d ok=%d", r, rep.state_drained, rep.seq_order_ok);
        printf("[burst-pure r%d] sent=%d drained=%d pump=%.2fms (%.0f ns/pkt, %.2f Mpkt/s) drain=%.3fms\n",
               r, BENCH_PACKETS, rep.state_drained, pump_ms, ns_per_pkt, ((double)BENCH_PACKETS / 1e6) / (pump_ms / 1000.0), (t2 - t1) / 1000.0);
    }

    cn_stats st, st2;
    cn_get_stats(c, &st);
    CHECK(st.expired + total_drained == total_sent, "burst pure conservation failed");

    uint32_t ctrl_cursor = g_burst.ctrl_seq;
    g_burst.ctrl_left = BENCH_MIXED_CTRL;
    cn_pump(c);
    g_burst.state_left = BENCH_MIXED_STATE;
    double tm0 = now_us();
    cn_pump(c);
    double tm1 = now_us();
    drain_report mrep;
    drain_all(c, &mrep, &ctrl_cursor);
    cn_get_stats(c, &st2);

    uint32_t mixed_exp = st2.expired - st.expired;
    CHECK(mrep.ctrl_drained == BENCH_MIXED_CTRL && mrep.ctrl_order_ok, "burst mixed ctrl");
    CHECK(mrep.state_drained == INBOX_UNREL_CAP && mrep.seq_order_ok, "burst mixed state");
    CHECK(mixed_exp + (uint32_t)mrep.state_drained == (uint32_t)BENCH_MIXED_STATE, "burst mixed conservation");
    CHECK(st2.expired_state == st2.expired, "burst mixed expired_state");

    printf("[burst-mixed] ctrl_pinned=%d state_sent=%d expired=%u drained=%d pump=%.2fms (%.0f ns/pkt)\n",
           BENCH_MIXED_CTRL, BENCH_MIXED_STATE, mixed_exp, mrep.state_drained, (tm1 - tm0) / 1000.0,
           (tm1 - tm0) * 1000.0 / (double)BENCH_MIXED_STATE);
    printf("[burst-summary] warm_avg_pump=%.2fms best=%.0f ns/pkt total_state_sent=%u total_expired=%u total_drained=%u\n",
           warm_sum_ms / (double)(BENCH_ROUNDS - 1), best_ns, total_sent + (uint32_t)BENCH_MIXED_STATE,
           st2.expired, total_drained + (uint32_t)mrep.state_drained);
    cn_free(c);
}

int main(void)
{
    test_sim_pure_burst();
    test_sim_mixed_and_pool_overflow();
    test_sim_interleaved_waves();
    bench_direct_queue();
    printf("%d checks, %d failed\n", g_checks, g_fails);
    return g_fails != 0;
}
