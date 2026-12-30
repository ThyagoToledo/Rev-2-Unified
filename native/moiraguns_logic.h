/* moiraguns_logic.h: pure rules of Moira's campaign firearms (p2_guns >= 1), replayed by tests/test_moiraguns.c.
 * Categories: the game's own id -> weapon type table (switch table of FUN_0065B910, exe 0x65B9D8 / 0x65B99C). */
#ifndef MOIRAGUNS_LOGIC_H
#define MOIRAGUNS_LOGIC_H

#include <stdint.h>

#define MG_CHAR_CLAIRE 0x16u
#define MG_CHAR_MOIRA 0x17u
#define MG_GUN_FIRST 20u         /* the gun entries 20..23: with all four full FUN_00993360 drops the selected weapon */
#define MG_GUN_END 24u
#define MG_STABLE_MS 3000u       /* a load / retry restores the inventory piece by piece: never grant into a half-restored one */

enum { MG_CAT_NONE = 0, MG_CAT_HANDGUN, MG_CAT_SHOTGUN, MG_CAT_SMG, MG_CAT_RIFLE, MG_CAT_SNIPER, MG_CAT_MAGNUM, MG_CAT_COUNT };

typedef struct { uint16_t first, last; uint8_t cat; } mg_range_t;

static inline int mg_category(uint32_t item)
{
    static const mg_range_t ranges[] = {
        {0x102, 0x102, MG_CAT_HANDGUN}, {0x105, 0x109, MG_CAT_HANDGUN}, {0x174, 0x178, MG_CAT_HANDGUN},
        {0x10C, 0x10D, MG_CAT_SHOTGUN}, {0x10F, 0x110, MG_CAT_SHOTGUN},
        {0x115, 0x118, MG_CAT_SMG},     {0x11C, 0x11E, MG_CAT_RIFLE},
        {0x125, 0x128, MG_CAT_SNIPER},  {0x12C, 0x130, MG_CAT_MAGNUM}
    };
    for (unsigned i = 0; i < sizeof ranges / sizeof ranges[0]; i++)
        if (item >= ranges[i].first && item <= ranges[i].last) return ranges[i].cat;
    return MG_CAT_NONE;
}

/* what Moira gets for Claire's gun: the same id (its model and banks are already loaded for Claire); an infinite gun is paired with the plain one */
static inline uint32_t mg_pair_item(uint32_t claire_item)
{
    int cat = mg_category(claire_item);
    if (!cat) return 0;
    if (claire_item == 0x102) return 0x105;   /* 0x102 is Natalia's: it gets no weapon object on anyone else */
    return claire_item;
}

typedef struct { int free_slots; unsigned cats; uint32_t first[MG_CAT_COUNT]; } mg_inv_t;

static inline void mg_inv_add(mg_inv_t *inv, uint32_t item)
{
    int cat = mg_category(item);
    if (!cat) return;
    if (!(inv->cats & (1u << cat))) inv->cats |= 1u << cat, inv->first[cat] = item;
}

/* state-driven: the first category Claire holds and Moira lacks; `blocked` = categories already tried and not seen arriving */
static inline uint32_t mg_next_grant(const mg_inv_t *claire, const mg_inv_t *moira, unsigned blocked)
{
#ifdef MG_MODEL_BEFORE_ARMED
    (void)claire, (void)moira, (void)blocked;
    return 0;
#else
    if (moira->free_slots <= 0) return 0;
    for (int cat = MG_CAT_HANDGUN; cat < MG_CAT_COUNT; cat++) {
        unsigned bit = 1u << cat;
        if ((claire->cats & bit) && !(moira->cats & bit) && !(blocked & bit)) return mg_pair_item(claire->first[cat]);
    }
    return 0;
#endif
}

typedef struct { uint32_t item, since; } mg_pending_t;

/* 1 once the same grant has been wanted for MG_STABLE_MS without a scene in between */
static inline int mg_stable(mg_pending_t *p, uint32_t item, int scene, uint32_t now)
{
    if (!item || scene) { p->item = 0; return 0; }
    if (p->item != item) { p->item = item, p->since = now; return 0; }
    if (now - p->since < MG_STABLE_MS) return 0;
    p->item = 0;
    return 1;
}

/* May the stock aim / fire / reload rules pull weapon slot 1 out? The base game keeps Moira's flashlight IN slot 1 (seen live: slot 1 holds 0x155),
 * so anything that is not a firearm must stay as it is without the mod. A firearm there is only for the human who controls her here:
 * the AI partner was never seen using one, and her puppet's hand follows its owner. */
static inline int mg_slot1_visible(int local, int firearm)
{
#ifdef MG_MODEL_BEFORE_LIGHT
    return local && firearm;
#else
    return !firearm || local;
#endif
}

#define MG_LIGHT_ITEM 0x155u   /* her flashlight, when a save already held a gun in slot 1 */

/* one press: from a drawn gun back to the flashlight (0), otherwise the last gun used, or the first by category then id (the game's wheel picks among guns) */
static inline uint32_t mg_toggle(const uint32_t *ids, int n, uint32_t drawn, uint32_t last)
{
#ifdef MG_MODEL_BEFORE_CYCLE
    (void)ids, (void)n, (void)drawn, (void)last;
    return 0;   /* it re-equipped what slot 1 held: the flashlight */
#else
    uint32_t after = 0, best = 0, best_key = 0;
#ifdef MG_MODEL_BEFORE_DIRECT
    (void)last;
    if (mg_category(drawn)) after = ((uint32_t)mg_category(drawn) << 16) | drawn;
#else
    if (drawn) return 0;
    for (int i = 0; i < n; i++)
        if (ids[i] == last && mg_category(last)) return last;
#endif
    for (int i = 0; i < n; i++) {
        int cat = mg_category(ids[i]);
        uint32_t key = ((uint32_t)cat << 16) | ids[i];
        if (cat && key > after && (!best || key < best_key)) best = ids[i], best_key = key;
    }
    return best;
#endif
}

/* May the game's own weapon keys / wheel work for her? The stock input ignores the support character's keys. */
static inline int mg_wheel_unlock(int local_moira, int has_firearm, int pad_toggle_held)
{
#ifdef MG_MODEL_BEFORE_WHEEL
    (void)local_moira, (void)has_firearm, (void)pad_toggle_held;
    return 0;
#else
    return local_moira && has_firearm && !pad_toggle_held;   /* the toggle's d-pad up is also a wheel button */
#endif
}

#define MG_HAND_SLOT1 1u
#define MG_HAND_LIGHT 4u

/* the gun to give back when the player returns: only the light in the hand forgets it (a holster or a knife does not) */
static inline uint32_t mg_remember(uint32_t prev, uint32_t slot1, unsigned hand)
{
    if (hand == MG_HAND_SLOT1 && mg_category(slot1)) return slot1;
    return hand == MG_HAND_LIGHT ? 0 : prev;
}

static inline uint32_t mg_restore(int online, int was_human, int human, uint32_t had)
{
#ifdef MG_MODEL_BEFORE_RESTORE
    (void)online, (void)was_human, (void)human, (void)had;
    return 0;
#else
    return !online && !was_human && human ? had : 0;
#endif
}

/* the small stack that comes with her first gun of a category when she holds none of that ammunition; 0 = nothing */
static inline uint32_t mg_ammo_of(int cat)
{
    static const uint16_t ammo[MG_CAT_COUNT] = {0, 0x201, 0x202, 0x20A, 0x203, 0x204, 0x205};
    return cat > MG_CAT_NONE && cat < MG_CAT_COUNT ? ammo[cat] : 0;
}

static inline uint32_t mg_starter_ammo(const mg_inv_t *before, int cat, int has_ammo_of_cat, unsigned *count)
{
    static const uint8_t stack[MG_CAT_COUNT] = {0, 15, 6, 30, 20, 5, 3};
#ifdef MG_MODEL_BEFORE_STARTER
    (void)before, (void)cat, (void)has_ammo_of_cat, (void)count, (void)stack;
    return 0;
#else
    if (cat <= MG_CAT_NONE || cat >= MG_CAT_COUNT || (before->cats & (1u << cat)) || has_ammo_of_cat) return 0;
    *count = stack[cat];
    return mg_ammo_of(cat);
#endif
}

/* The game's own light use (FUN_00705B10 and others) calls FUN_006F1A30 with her flashlight, which takes the hand AND slot 1:
 * refused only while she holds a gun there. Scenes and the mod's own way back (slot 1 written first) pass. */
static inline int mg_keep_gun(int mine, int gun_in_hand, int obj_is_light, int scene)
{
#ifdef MG_MODEL_BEFORE_KEEP
    (void)mine, (void)gun_in_hand, (void)obj_is_light, (void)scene;
    return 0;
#else
    return mine && gun_in_hand && obj_is_light && !scene;
#endif
}

/* Z with a gun in her hand brings the lantern back (1 = go to the light); it never draws a gun: with the lantern in the hand Z stays the game's own key */
static inline int mg_light_key(int mine, int gun_in_hand, int key_edge)
{
#ifdef MG_MODEL_BEFORE_ZKEY
    (void)mine, (void)gun_in_hand, (void)key_edge;
    return 0;
#else
    return mine && gun_in_hand && key_edge;
#endif
}

/* Is Z kept away from the game? While her own human holds the gun (not paused, no scene) it must not also do its stock function, and the press that brought the lantern stays
 * hidden until the key is up */
static inline int mg_z_block(int was_blocking, int mine, int gun_in_hand, int paused, int scene, int key_down)
{
#ifdef MG_MODEL_BEFORE_ZKEY
    (void)was_blocking, (void)mine, (void)gun_in_hand, (void)paused, (void)scene, (void)key_down;
    return 0;
#else
    if (mine && gun_in_hand && !paused && !scene) return 1;
    return was_blocking && key_down;
#endif
}

/* NULL = the press is taken */
static inline const char *mg_refusal(int human, int paused, int scene, int aiming)
{
    if (!human) return "Moira is not controlled by a human (switch to her)";
    if (paused) return "the game is paused";
    if (scene) return "a scene is playing";
    if (aiming) return "she is aiming";
    return NULL;
}

/* which of two players is Moira next to Claire: 0, 1 or -1 (Barry / Natalia, one player alone) */
static inline int mg_moira_of(unsigned char0, unsigned char1)
{
    if (char0 == MG_CHAR_MOIRA && char1 == MG_CHAR_CLAIRE) return 0;
    if (char1 == MG_CHAR_MOIRA && char0 == MG_CHAR_CLAIRE) return 1;
    return -1;
}

/* p2_guns=0 turns everything off; online also needs the session's two slots */
static inline int mg_may_run(int p2_guns, int online, int net_slots_ok)
{
#ifdef MG_MODEL_BEFORE_OFFLINE
    return p2_guns && online && net_slots_ok;
#else
    return p2_guns && (!online || net_slots_ok);
#endif
}

#ifndef CP_SESS_NOGUNS
#define CP_SESS_NOGUNS 0x20u
#endif
/* both PCs follow the host; outside a session the own setting decides */
static inline int mg_allowed(int in_session, unsigned sess_flags, int own)
{
#ifdef MG_MODEL_BEFORE_SWITCH
    (void)in_session, (void)sess_flags;
    return own != 0;
#else
    return in_session ? !(sess_flags & CP_SESS_NOGUNS) : own != 0;
#endif
}

/* switched off while she holds a gun (or a save made with one): the flashlight goes back, never in a scene or a pause */
static inline int mg_off_restore(int allowed, int gun_in_slot1, int scene, int refused) { return !allowed && gun_in_slot1 && !scene && !refused; }

/* player +0x7920: 0 a human of this PC, 1 the game's AI, 2 the remote puppet */
static inline int mg_human(unsigned kind) { return (kind & 0xFFu) == 0; }

/* offline the player switched away from her: the AI keeps the flashlight */
static inline int mg_force_light(int human, int firearm_in_slot1) { return !human && firearm_in_slot1; }

/* split screen: the keyboard is seat 0's device */
static inline int mg_keyboard_ok(int two_humans, unsigned seat) { return !two_humans || seat == 0; }

#endif /* MOIRAGUNS_LOGIC_H */
