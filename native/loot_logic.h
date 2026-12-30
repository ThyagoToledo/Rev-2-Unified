/* Equal loot: ammo, herbs and throwables give one copy to EACH human. Pure rules (tests/test_loot.c); the game side is loot.inc. */
#ifndef LOOT_LOGIC_H
#define LOOT_LOGIC_H
#include <stdio.h>
#include <string.h>

#define LT_SESS_SHARED 0x10u   /* cp_session.flags: the host turned equal loot off; bits 0..3 are downed / bleed-out / Continue */
#define LT_INI_MARK "rev2cp_defaults"
#define LT_KEPT_MAX 96
#define LT_GIVEN_MAX 64
#define LT_DROP_MAX 64

enum { LT_CONSUME = 0, LT_KEEP, LT_GIVE, LT_IGNORE };

typedef struct { int a; unsigned b, c; } lt_layout;
typedef struct { unsigned flag, item, count; } lt_drop;
typedef struct { lt_layout from; unsigned id; int open; } lt_made;   /* a drop this PC made: the box / enemy it came from and the item object's number here */
typedef struct {
    lt_layout kept[LT_KEPT_MAX];
    lt_drop given[LT_GIVEN_MAX];
    lt_made made[LT_DROP_MAX];
    unsigned kept_n, given_n, twins, made_n;
} lt_state_t;

static inline void lt_reset(lt_state_t *s) { memset(s, 0, sizeof *s); }

/* both PCs follow the host; outside a session the own ini decides */
static inline int lt_equal(int in_session, unsigned sess_flags, int own_mode) { return in_session ? !(sess_flags & LT_SESS_SHARED) : own_mode == 1; }

static inline int lt_kept_has(const lt_state_t *s, int a, unsigned b, unsigned c)
{
    for (unsigned i = 0; i < s->kept_n && i < LT_KEPT_MAX; i++)
        if (s->kept[i].a == a && s->kept[i].b == b && s->kept[i].c == c) return 1;
    return 0;
}

static inline void lt_keep(lt_state_t *s, int a, unsigned b, unsigned c)
{
#ifndef LT_MODEL_BEFORE_SHARE
    if (!lt_kept_has(s, a, b, c)) s->kept[s->kept_n++ % LT_KEPT_MAX] = (lt_layout){a, b, c};
#else
    (void)s, (void)a, (void)b, (void)c;
#endif
}

/* The other human picked something up. A dropped item has no layout (a < 0, the same -1,255,65535 for every drop): looking it up here could hit ANOTHER drop. */
static inline int lt_partner_pickup(int equal, int shareable, int a)
{
#ifndef LT_MODEL_BEFORE_SHARE
    if (!equal) return LT_CONSUME;
    if (a < 0) return shareable ? LT_GIVE : LT_IGNORE;
    return shareable ? LT_KEEP : LT_CONSUME;
#else
    (void)a;
    return equal && shareable ? LT_IGNORE : LT_CONSUME;
#endif
}

/* Each player has the own drop of a box: both PCs drop it, and a pick-up names the box (or the enemy) its item came from. A PC that made a drop of the same source gives no copy. */
static inline void lt_made_note(lt_state_t *s, int a, unsigned b, unsigned c, unsigned id)
{
    if (id) s->made[s->made_n++ % LT_DROP_MAX] = (lt_made){{a, b, c}, id, 1};
}

/* the source of the item object with this number, 0 = not a drop of this PC */
static inline const lt_layout *lt_made_from(const lt_state_t *s, unsigned id)
{
    for (unsigned i = 0; id && i < s->made_n && i < LT_DROP_MAX; i++)
        if (s->made[i].id == id) return &s->made[i].from;
    return NULL;
}

/* 1 = this PC made its own drop of that source (each one counts once: an enemy placed again can drop again) */
static inline int lt_made_own(lt_state_t *s, int a, unsigned b, unsigned c)
{
#ifndef LT_MODEL_BEFORE_OWN_DROP
    for (unsigned i = 0; i < s->made_n && i < LT_DROP_MAX; i++)
        if (s->made[i].open && s->made[i].from.a == a && s->made[i].from.b == b && s->made[i].from.c == c) {
            s->made[i].open = 0;
            return 1;
        }
#else
    (void)s, (void)a, (void)b, (void)c;
#endif
    return 0;
}

/* The replay of the partner's break: does the box drop here too? Not in shared loot, and not a fixed item (kind >= 4) that exists once (weapon, key, file). */
static inline int lt_box_drops_here(int equal, int hooked, unsigned kind, int shareable)
{
#ifndef LT_MODEL_BEFORE_OWN_DROP
    return equal && hooked && (kind < 4 || shareable);
#else
    (void)equal, (void)hooked, (void)kind, (void)shareable;
    return 0;
#endif
}

/* The box's +0x4528 is its item id (below 4: drawn by the game) and +0x452C the amount: cSmWoodBoxAct_Break_start 0x803380 hands them to 0x6417D0 in that order. */
static inline unsigned lt_box_item(unsigned w4528, unsigned w452c)
{
#ifndef LT_MODEL_BEFORE_BOX_ITEM
    (void)w452c;
    return w4528;
#else
    (void)w4528;
    return w452c;
#endif
}

/* one digest of the partner's placed items: 1 = consume this PC's object now */
static inline int lt_item_gone(const lt_state_t *s, int a, unsigned b, unsigned c, unsigned char *absent)
{
    if (lt_kept_has(s, a, b, c)) return 0;
    return ++*absent >= 3;
}

/* a box both humans broke in the same moment dropped on both PCs: neither is given the other's */
static inline int lt_box_twin(int act, int prev, int local_act, int drop_suppressed) { return act == 1 && prev == 0 && local_act == 1 && !drop_suppressed; }

enum { LT_GAVE = 0, LT_DUP, LT_TWIN, LT_REFUSED };
typedef int (*lt_put_fn)(void *ctx, unsigned item, unsigned count);

/* flag = the object's number on the picker's PC (0: unknown): the same object is never given twice. A refusal (full inventory) is not remembered. */
static inline int lt_give(lt_state_t *s, unsigned flag, unsigned item, unsigned count, lt_put_fn put, void *ctx)
{
    unsigned n = s->given_n < LT_GIVEN_MAX ? s->given_n : LT_GIVEN_MAX;
    for (unsigned i = 0; flag && i < n; i++)
        if (s->given[i].flag == flag && s->given[i].item == item && s->given[i].count == count) return LT_DUP;
    if (s->twins) {
        s->twins--;
        return LT_TWIN;
    }
    if (!put(ctx, item, count)) return LT_REFUSED;
    s->given[s->given_n++ % LT_GIVEN_MAX] = (lt_drop){flag, item, count};
    return LT_GAVE;
}

/* offline campaign: does the other local character get a copy of what this human just picked up? `shareable` = the co-op's classes */
static inline int lt_offline_copy(int online, int loot_mode, int picker_human, int shareable, int ammo, int other_natalia)
{
#ifdef LT_MODEL_BEFORE_OFFLINE_COPY
    (void)online, (void)loot_mode, (void)picker_human, (void)shareable, (void)ammo, (void)other_natalia;
    return 0;
#else
    return !online && loot_mode == 1 && picker_human && shareable && !(ammo && other_natalia);
#endif
}

static inline int lt_key_is(const char *line, const char *key)
{
    size_t n = strlen(key);
    return !strncmp(line, key, n) && line[n] == '=';
}

/* 0.4.0, once: inis written before carry p2_guns=0 / loot_mode=0 nobody chose. Only those two lines change and the mark is added. 0 = nothing to do (or no room). */
static inline int lt_ini_migrate(const char *in, char *out, size_t cap)
{
    const char *p;
    for (p = in; *p; p += strcspn(p, "\n"), p += *p == '\n')
        if (lt_key_is(p, LT_INI_MARK)) return 0;
    size_t o = 0;
    for (p = in; *p;) {
        size_t len = strcspn(p, "\n");
        len += p[len] == '\n';
        if (!lt_key_is(p, "p2_guns") && !lt_key_is(p, "loot_mode")) {
            if (o + len >= cap) return 0;
            memcpy(out + o, p, len), o += len;
        }
        p += len;
    }
    int n = snprintf(out + o, cap - o, "%sp2_guns=1\r\nloot_mode=1\r\n" LT_INI_MARK "=40\r\n", o && out[o - 1] != '\n' ? "\r\n" : "");
    return n > 0 && (size_t)n < cap - o;
}
#endif
