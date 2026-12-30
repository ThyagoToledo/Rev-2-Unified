/* The measured line about the connection (netstat.inc, tests/test_netstat.c): pure. It never names an address or an account. */
#ifndef NETSTAT_LOGIC_H
#define NETSTAT_LOGIC_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define NS_EVERY_MS 5000u
#define NS_FRESH_MS 5000u

typedef struct {
    int ok, ping;               /* ms, -1 unknown */
    int near_pct, far_pct;      /* delivered packets as Steam sees them from here / from the partner, -1 unknown */
    int wait_u, wait_r, unacked;   /* bytes: waiting to be sent (unreliable, reliable), sent and not confirmed */
    int queue_ms, relay;        /* relay: 1 through Steam's relays, 0 direct, -1 unknown */
    uint32_t not_sent;          /* positions Steam dropped because they could not leave soon, in all */
    uint32_t t;                 /* when it was read */
} ns_link;

static inline int ns_i32(const uint8_t *p) { int v; memcpy(&v, p, 4); return v; }
static inline int ns_pct(const uint8_t *p) { float f; memcpy(&f, p, 4); return f >= 0.0f && f <= 1.0f ? (int)(f * 100.0f + 0.5f) : -1; }

/* SteamNetConnectionRealTimeStatus_t and SteamNetConnectionInfo_t of steamnetworkingtypes.h. Each names the state too: when that differs from the call's answer the layout is not
 * the one we know and nothing of it is used. */
static inline void ns_from_steam(ns_link *l, int state, const uint8_t *st, const uint8_t *info)
{
    memset(l, 0, sizeof *l);
    l->ping = l->near_pct = l->far_pct = l->relay = -1;
    if (state <= 0 || ns_i32(st) != state) return;
    l->ok = 1, l->ping = ns_i32(st + 4) >= 0 ? ns_i32(st + 4) : -1;
    l->near_pct = ns_pct(st + 8), l->far_pct = ns_pct(st + 12);
    l->wait_u = ns_i32(st + 36), l->wait_r = ns_i32(st + 40), l->unacked = ns_i32(st + 44);
    int64_t us;
    memcpy(&us, st + 48, 8);
    l->queue_ms = us <= 0 ? 0 : us > 60000000 ? 60000 : (int)(us / 1000);
    if (ns_i32(info + 176) == state) l->relay = ns_i32(info + 172) != 0 || (ns_i32(info + 440) & 16);
    if (l->relay > 0) l->relay = 1;
}

/* arrivals: how many since the last line and the longest silence between two */
typedef struct { uint32_t last, n, worst; } ns_gap;
static inline void ns_arrived(ns_gap *g, uint32_t now)
{
    if (g->last && now - g->last > g->worst) g->worst = now - g->last;
    g->last = now ? now : 1, g->n++;
}

/* events are numbered by their sender; the channel keeps them all and in order, so a jump means the mod lost one */
typedef struct { uint16_t last; int have; } ns_seq;
static inline unsigned ns_skipped(ns_seq *s, uint16_t seq)
{
    unsigned n = s->have ? (uint16_t)(seq - s->last - 1) : 0;
    s->last = seq, s->have = 1;
    return n;
}

typedef struct { uint32_t states, lost, expired, events, skipped, bad; } ns_count;   /* running totals of the session */

static inline int ns_line(char *out, size_t size, const char *way, int rtt, const ns_link *l, const ns_count *now, const ns_count *was, const ns_gap *g, uint32_t t, uint32_t span_ms)
{
    int fresh = l->ok && t - l->t < NS_FRESH_MS, o;
    char q[120] = "";
    if (fresh) {
        char a[16] = "?", b[16] = "?";
        if (l->near_pct >= 0) snprintf(a, sizeof a, "%d%%", l->near_pct);
        if (l->far_pct >= 0) snprintf(b, sizeof b, "%d%%", l->far_pct);
        snprintf(q, sizeof q, ", route %s, quality %s here / %s there, waiting %d + %d B (%d ms), unconfirmed %d B", l->relay < 0 ? "?" : l->relay ? "relay" : "direct", a, b, l->wait_u, l->wait_r,
                 l->queue_ms, l->unacked);
    }
    uint32_t states = now->states - was->states, lost = now->lost - was->lost, silent = g->last ? t - g->last : 0;
    o = snprintf(out, size, "net: %u.%u s: %s, ping %d ms%s; partner states %u, lost %u (%u%%), late %u; events %u, skipped %u, unreadable %u", span_ms / 1000, span_ms % 1000 / 100, way,
                 fresh && l->ping >= 0 ? l->ping : rtt, q, states, lost, states + lost ? lost * 100u / (states + lost) : 0, now->expired - was->expired, now->events - was->events, now->skipped - was->skipped,
                 now->bad - was->bad);
    if (o > 0 && (size_t)o < size && fresh && l->not_sent) o += snprintf(out + o, size - (size_t)o, "; not sent in time %u in all", l->not_sent);
    if (o > 0 && (size_t)o < size && g->n) o += snprintf(out + o, size - (size_t)o, "; enemy batches %u, longest silence %u ms", g->n, g->worst > silent ? g->worst : silent);
    return o;
}
#endif
