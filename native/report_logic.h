/* report_logic.h: the ring of the last events and the filter for the special log (proxy.c keeps the ring, debugpanel.inc writes the report; tests/test_panels2.c).
 * -DRP_MODEL_BEFORE_<RING|PRIVACY> drop one rule each and must FAIL the tests. */
#ifndef REPORT_LOGIC_H
#define REPORT_LOGIC_H

#include <stdio.h>
#include <string.h>

#define RP_EVENTS 10
#define RP_TEXT 200

typedef struct { char line[RP_EVENTS][RP_TEXT]; int next, count; } rp_ring;

static inline void rp_push(rp_ring *r, const char *text)
{
#ifdef RP_MODEL_BEFORE_RING
    if (r->count == RP_EVENTS) return;
#endif
    snprintf(r->line[r->next], RP_TEXT, "%s", text);
    r->next = (r->next + 1) % RP_EVENTS;
    if (r->count < RP_EVENTS) r->count++;
}
/* i = 0 is the oldest kept */
static inline const char *rp_get(const rp_ring *r, int i) { return i < 0 || i >= r->count ? NULL : r->line[(r->next + RP_EVENTS - r->count + i) % RP_EVENTS]; }

static inline int rp_is_error(const char *line)
{
    static const char *const words[] = {"cannot", "failed", "not the expected", "differ", "FAIL"};
    if (!strncmp(line, "event:", 6)) return 0;
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++)
        if (strstr(line, words[i])) return 1;
    return 0;
}

static inline int rp_digit(char c) { return c >= '0' && c <= '9'; }
static inline int rp_hex(char c) { return rp_digit(c) || ((c | 32) >= 'a' && (c | 32) <= 'f'); }
static inline int rp_ipv4(const char *s)
{
    const char *p = s;
    for (int i = 0; i < 4; i++) {
        int n = 0;
        while (rp_digit(*p)) p++, n++;
        if (n < 1 || n > 3) return 0;
        if (i < 3 && *p++ != '.') return 0;
    }
    return rp_digit(*p) ? 0 : (int)(p - s);
}
static inline int rp_same(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (!x || x != y) return 0;
    }
    return 1;
}
static inline void rp_put(char *out, size_t size, size_t *n, const char *s, size_t len)
{
    for (size_t i = 0; i < len && *n + 1 < size; i++) out[(*n)++] = s[i];
}

/* one line without folders, IP addresses, Steam ids, names Steam printed after an id, or any of `secrets` (Windows user, player names, host address) */
static inline void rp_scrub(const char *in, char *out, size_t size, const char *const *secrets, int nsecrets)
{
    size_t n = 0;
    if (!size) return;
#ifdef RP_MODEL_BEFORE_PRIVACY
    (void)secrets, (void)nsecrets;
    snprintf(out, size, "%s", in);
    return;
#endif
    const char *p = in;
    int after_id = 0;
    while (*p) {
        char prev = p == in ? ' ' : p[-1];
        int word_start = !rp_digit(prev) && !((prev | 32) >= 'a' && (prev | 32) <= 'z');
        int drive = word_start && (p[0] | 32) >= 'a' && (p[0] | 32) <= 'z' && p[1] == ':' && (p[2] == '\\' || p[2] == '/');
        int unc = p[0] == '\\' && p[1] == '\\' && p[2] && p[2] != '\\';
        if (drive || unc) {   /* a path: only the file name stays (paths have spaces, so it runs to a quote or the end of the line) */
            const char *end = p, *base;
            while (*end && *end != '"' && *end != '\n' && *end != '\r') end++;
            for (base = end; base > p && base[-1] != '\\' && base[-1] != '/';) base--;
            rp_put(out, size, &n, "<pasta>\\", 8);
            rp_put(out, size, &n, base, (size_t)(end - base));
            char file[260];
            snprintf(file, sizeof file, "%.*s", (int)(end - base), base);
            for (int i = 0; i < nsecrets; i++)
                if (secrets[i] && strlen(secrets[i]) >= 3 && strstr(file, secrets[i])) {
                    n -= n >= strlen(file) ? strlen(file) : n;
                    rp_put(out, size, &n, "<arquivo>", 9);
                    break;
                }
            p = end;
            continue;
        }
        int hit = 0;
        for (int i = 0; i < nsecrets && !hit; i++) {
            size_t len = secrets[i] ? strlen(secrets[i]) : 0;
            if (len >= 3 && rp_same(p, secrets[i], len)) rp_put(out, size, &n, "<nome>", 6), p += len, hit = 1;
        }
        if (hit) continue;
        if (word_start && rp_digit(*p)) {
            int ip = rp_ipv4(p), run = 0;
            if (ip) {
                rp_put(out, size, &n, "<ip>", 4), p += ip;
                continue;
            }
            while (rp_hex(p[run])) run++;
            int dec = 0;
            while (rp_digit(p[dec])) dec++;
            if (dec >= 15 || (run == 16 && !strncmp(p, "01100001", 8))) {
                rp_put(out, size, &n, "<steamid>", 9), p += dec >= 15 ? dec : run;
                after_id = 1;
                continue;
            }
        }
        if (*p == '"' && after_id) {
            const char *end = strchr(p + 1, '"');
            if (end) {
                rp_put(out, size, &n, "\"<nome>\"", 8), p = end + 1, after_id = 0;
                continue;
            }
        }
        if (!strncmp(p, "name '", 6)) {
            const char *end = strchr(p + 6, '\'');
            if (end) {
                rp_put(out, size, &n, "name '<nome>'", 13), p = end + 1;
                continue;
            }
        }
        if (*p != ' ') after_id = 0;
        rp_put(out, size, &n, p, 1), p++;
    }
    out[n] = 0;
}

#endif
