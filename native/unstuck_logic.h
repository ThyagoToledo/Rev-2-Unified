/* unstuck_logic.h: the "free my character" key, the pure part (unstuck.inc; tests/test_unstuck.c). No windows.h, no game memory.
 * Hold the key 1 s: the local human goes back to idle. Keep holding to 3 s: it also moves to the partner (stuck in geometry).
 * Also the walk lock a script left on (us_walk_lock_step).
 * -DUS_MODEL_NO_REFUSAL (a rule that never refuses) and -DUS_MODEL_BEFORE_WALK_LOCK (never unlocks) must FAIL the tests. */
#ifndef UNSTUCK_LOGIC_H
#define UNSTUCK_LOGIC_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define US_HOLD_IDLE_MS 1000u
#define US_HOLD_MOVE_MS 3000u
#define US_COOLDOWN_MS 10000u
#define US_SCRIPTED_MIN_MS 5000u    /* doors, levers and pickups are scripted actions too, a few seconds each: not cut short */
#define US_STUCK_SCENE_MS 12000u    /* past 12 s a scripted action with a playing partner counts as a stuck scene */
#define US_DEFAULT_VK 0x77          /* F8: neither the game's config.ini nor the mod binds it */
#define US_DEFAULT_PAD 0x0380u      /* LB + RB + R3 (not the L3 + R3 of the partner gate's call) */

/* ---- the settings: rev2_coop.ini unstuck_key = F1..F12 | a letter or digit | off; unstuck_pad = a hex mask of XInput buttons | 0 ---- */
static int us_key_parse(const char *s)
{
    if (!s || !s[0]) return US_DEFAULT_VK;
    if (!strcmp(s, "0") || !strcmp(s, "off") || !strcmp(s, "OFF")) return 0;
    char c = s[0] >= 'a' && s[0] <= 'z' ? (char)(s[0] - 32) : s[0];
    if (c == 'F' && s[1]) {
        int n = atoi(s + 1);
        return n >= 1 && n <= 12 ? 0x70 + n - 1 : US_DEFAULT_VK;
    }
    if (!s[1] && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return c;
    return US_DEFAULT_VK;
}
static void us_key_name(int vk, char *out, size_t size)
{
    if (vk >= 0x70 && vk <= 0x7B) snprintf(out, size, "F%d", vk - 0x70 + 1);
    else if (vk) snprintf(out, size, "%c", vk);
    else snprintf(out, size, "off");
}
static unsigned us_pad_parse(const char *s)
{
    char *end = NULL;
    if (!s || !s[0]) return US_DEFAULT_PAD;
    unsigned long v = strtoul(s, &end, 0);
    return end == s || v > 0xFFFFu ? US_DEFAULT_PAD : (unsigned)v;
}
static int us_pad_down(unsigned buttons, unsigned mask) { return mask && (buttons & mask) == mask; }
/* "LB+RB+R3"; empty for no buttons */
static void us_pad_name(unsigned mask, char *out, size_t size)
{
    static const struct { unsigned bit; const char *name; } b[] = {{0x0100, "LB"}, {0x0200, "RB"}, {0x0040, "L3"}, {0x0080, "R3"}, {0x0020, "Back"}, {0x0010, "Start"},
        {0x0001, "Up"}, {0x0002, "Down"}, {0x0004, "Left"}, {0x0008, "Right"}, {0x1000, "A"}, {0x2000, "B"}, {0x4000, "X"}, {0x8000, "Y"}};
    size_t o = 0;
    if (size) out[0] = 0;
    for (unsigned i = 0; i < sizeof b / sizeof b[0] && o < size; i++)
        if (mask & b[i].bit) o += (size_t)snprintf(out + o, size - o, "%s%s", o ? "+" : "", b[i].name);
}

/* ---- the hold: each level fires once per press ---- */
typedef struct { uint32_t t0; int down, fired; } us_hold;
static int us_hold_step(us_hold *h, int down, uint32_t now)
{
    if (!down) {
        h->down = h->fired = 0;
        return 0;
    }
    if (!h->down) h->down = 1, h->fired = 0, h->t0 = now;
    if (h->fired == 0 && now - h->t0 >= US_HOLD_IDLE_MS) return h->fired = 1;
    if (h->fired == 1 && now - h->t0 >= US_HOLD_MOVE_MS) return h->fired = 2;
    return 0;
}

/* without a session only the first level acts (there is no partner sample to move to) and only on a human of this PC (+0x7920 = 0) */
static int us_solo_level(int in_session, unsigned kind, int level)
{
#ifdef US_MODEL_BEFORE_SOLO
    (void)in_session, (void)kind, (void)level;
    return 0;
#else
    return !in_session && !(kind & 0xFFu) && level == 1;
#endif
}

/* ---- the walk lock (player+0x7900, PlayerAttr type 9) that Voice_GinaSerch switches off only when its second voice line ends ---- */
#define US_WALK_BIT 0x20000000u
#define US_WALK_AREA 100u           /* no other script of this area sets type 9: past the markers no lock is legitimate */
#define US_WALK_LOCK_MS 3000u
typedef struct { uint32_t t0; int running; } us_walk_lock;
/* 1 = switch the lock off now; marker = SF[129], SF[196] or SF[219] */
static int us_walk_lock_step(us_walk_lock *w, unsigned area, int locked, int marker, uint32_t now)
{
#ifdef US_MODEL_BEFORE_WALK_LOCK
    (void)w, (void)area, (void)locked, (void)marker, (void)now;
    return 0;
#else
    if (area != US_WALK_AREA || !locked || !marker) return w->running = 0;
    if (!w->running) w->running = 1, w->t0 = now;
    if (now - w->t0 < US_WALK_LOCK_MS) return 0;
    w->t0 = now;   /* still locked after this try: again only after another full wait */
    return 1;
#endif
}

/* ---- may the key act now? ---- */
enum us_result { US_OK = 0, US_DEAD, US_GRAB, US_SCENE, US_BUSY, US_WAIT };
typedef struct {
    int dead;              /* dead, or lying (downed) */
    int held;              /* glue_is_held() */
    int holder_alive;      /* the enemy that holds is found and has hp */
    int scripted;          /* the action is INT_MIN */
    uint32_t scripted_ms;  /* for how long */
    int scene;             /* a demo runs, or this PC's copy of a triggered scene has not ended */
    int partner_playing;   /* a sample of the partner that is in no cutscene and no load */
    int used;              /* the key already worked once */
    uint32_t since_use_ms;
} us_facts;

static int us_decide(const us_facts *f)
{
#ifdef US_MODEL_NO_REFUSAL
    (void)f;
    return US_OK;
#else
    if (f->dead) return US_DEAD;
    if (f->held && f->holder_alive) return US_GRAB;
    /* an orphaned hold (e.g. uSm1871 sDemo slot 4 with no living enemy holder) must break out immediately */
    int orphan_hold = f->held && !f->holder_alive;
    int stuck_scene = f->scripted && f->scripted_ms >= US_STUCK_SCENE_MS && f->partner_playing;
    if (f->scene && !stuck_scene && !orphan_hold) return US_SCENE;
    if (f->scripted && f->scripted_ms < US_SCRIPTED_MIN_MS && !orphan_hold) return US_BUSY;
    if (f->used && f->since_use_ms < US_COOLDOWN_MS) return US_WAIT;
    return US_OK;
#endif
}

#endif
