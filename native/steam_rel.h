/*
 * steam_rel.h: numbered and confirmed reliable messages over the Steam pipe (coop_steam.c, tests/test_steam_rel.c). Pure: no Steam, no clock of its own.
 *
 * Steam delivers a reliable message once and in order, but only within one session. A session that breaks is renewed by the next send
 * (AutoRestartBrokenSession), and what was under way in the old one is gone without a word: a death, a door or an item the partner never hears of.
 * So the sender keeps every message until the other side confirms it, and sends it again when the confirmation says there is a hole or does not come.
 *   'R' u8 channel, u32 stream, u32 seq, data      reliable
 *   'A' u32 stream, u32 next, u8 hole              unreliable: everything before `next` arrived
 * A stream starts at 0; its number is new for every link, so a partner who restarted is noticed.
 */
#ifndef STEAM_REL_H
#define STEAM_REL_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SR_HEAD 10u
#define SR_ACK 10u
#define SR_MAX_MSGS 4096u
#define SR_MAX_BYTES (1024u * 1024u)
#define SR_WAIT_MS 1500u        /* no confirmation for this long: send again, then twice as long up to ... */
#define SR_WAIT_MAX_MS 4000u
#define SR_HOLE_MS 250u         /* a reported hole is filled at most this often: the answer needs a round trip */
#define SR_BURST 64u

typedef struct sr_msg {
    struct sr_msg *next;
    uint32_t seq;
    size_t len;                 /* of wire */
    uint8_t wire[];
} sr_msg;

typedef struct {
    uint32_t tx_id, tx_next, t_try, wait;
    sr_msg *head, *tail;
    uint32_t n, bytes, again;
    uint32_t rx_id, rx_next;
    int rx_have, ack_due;
    uint32_t ack_id, ack_next;
    uint8_t ack_hole;
} sr_t;

static inline void sr_clear(sr_t *s)
{
    while (s->head) {
        sr_msg *m = s->head;
        s->head = m->next;
        free(m);
    }
    memset(s, 0, sizeof *s);
}

static inline void sr_start(sr_t *s, uint32_t stream)
{
    sr_clear(s);
    s->tx_id = stream, s->wait = SR_WAIT_MS;
}

static inline void sr_stamp(const sr_t *s, sr_msg *m)
{
    memcpy(m->wire + 2, &s->tx_id, 4), memcpy(m->wire + 6, &m->seq, 4);
}

/* keeps a copy and returns what to send, NULL = too much is unconfirmed (or no memory): the link is of no use any more */
static inline const sr_msg *sr_put(sr_t *s, uint8_t channel, const void *data, size_t len, uint32_t now)
{
    if (s->n >= SR_MAX_MSGS || s->bytes + len > SR_MAX_BYTES) return NULL;
    sr_msg *m = (sr_msg *)malloc(sizeof *m + SR_HEAD + len);
    if (!m) return NULL;
    m->next = NULL, m->seq = s->tx_next++, m->len = SR_HEAD + len;
    m->wire[0] = 'R', m->wire[1] = channel;
    sr_stamp(s, m);
    if (len) memcpy(m->wire + SR_HEAD, data, len);
    if (!s->head) s->head = m, s->t_try = now, s->wait = SR_WAIT_MS;
    else s->tail->next = m;
    s->tail = m, s->n++, s->bytes += (uint32_t)len;
    return m;
}

/* an 'R' arrived: 1 = hand it on, 0 = seen before, or something before it is missing (it comes again) */
static inline int sr_in(sr_t *s, const uint8_t *m, size_t n)
{
    uint32_t id, seq;
    if (n < SR_HEAD) return 0;
    memcpy(&id, m + 2, 4), memcpy(&seq, m + 6, 4);
    int fresh = !s->rx_have || id != s->rx_id, take = 0;
    s->ack_due = 1, s->ack_id = id, s->ack_hole = 0;
    if (fresh && seq == 0) s->rx_have = 1, s->rx_id = id, s->rx_next = 1, take = 1;
    else if (fresh) {
        s->ack_next = 0, s->ack_hole = 1;
        return 0;
    } else if (seq == s->rx_next) s->rx_next++, take = 1;
    else if ((int32_t)(seq - s->rx_next) > 0) s->ack_hole = 1;
    s->ack_next = s->rx_next;
    return take;
}

static inline void sr_ack_write(sr_t *s, uint8_t out[SR_ACK])
{
    out[0] = 'A';
    memcpy(out + 1, &s->ack_id, 4), memcpy(out + 5, &s->ack_next, 4);
    out[9] = s->ack_hole;
    s->ack_due = 0;
}

/* an 'A' arrived; new_stream: used when the partner knows nothing of this stream any more. 1 = send the waiting ones again now */
static inline int sr_ack_in(sr_t *s, const uint8_t *m, size_t n, uint32_t now, uint32_t new_stream)
{
    uint32_t id, next;
    if (n < SR_ACK) return 0;
    memcpy(&id, m + 1, 4), memcpy(&next, m + 5, 4);
    if (id != s->tx_id || (int32_t)(next - s->tx_next) > 0) return 0;
    int moved = 0;
    while (s->head && (int32_t)(s->head->seq - next) < 0) {
        sr_msg *d = s->head;
        s->head = d->next, s->n--, s->bytes -= (uint32_t)(d->len - SR_HEAD), moved = 1;
        free(d);
    }
    if (moved) s->t_try = now, s->wait = SR_WAIT_MS;
    if (!s->head) {
        s->tail = NULL;
        return 0;
    }
    if (!m[9]) return 0;
    if (next == 0 && s->head->seq != 0) {   /* the partner restarted: the numbers it could still accept are gone */
        s->tx_id = new_stream, s->tx_next = 0;
        for (sr_msg *k = s->head; k; k = k->next) k->seq = s->tx_next++, sr_stamp(s, k);
        s->t_try = now;
        return 1;
    }
    if (now - s->t_try < SR_HOLE_MS && !moved) return 0;
    s->t_try = now;
    return 1;
}

/* 1 = nothing was confirmed for too long: send the waiting ones again */
static inline int sr_late(sr_t *s, uint32_t now)
{
    if (!s->head || now - s->t_try < s->wait) return 0;
    s->t_try = now;
    s->wait = s->wait * 2 > SR_WAIT_MAX_MS ? SR_WAIT_MAX_MS : s->wait * 2;
    return 1;
}

#endif
