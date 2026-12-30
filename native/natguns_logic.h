/* natguns_logic.h: pure rules of Natalia's campaign firearms next to Barry, on top of moiraguns_logic.h; replayed by tests/test_natguns.c.
 *
 * Static analysis: 0x102 is the game's own pistol for her (its archive brings pl2400NbB / pl2400CnB, her aim banks). Without the bonus bit 1 (save +0x123530) FUN_00713BD0 takes it
 * away and FUN_006F65C0 does not restore it. The other guns' banks hold the same motions on the same skeleton the game already plays on her (pl2000AcA); the two she lacks are the common
 * motions with a one-handed and a two-handed gun (pl2000WhA / WrA: 0x70C724 keeps them in entries 2 and 3 of the table at player +0x7A90, FUN_0070FC40 picks one when a gun is drawn). */
#ifndef NATGUNS_LOGIC_H
#define NATGUNS_LOGIC_H
#include "moiraguns_logic.h"

#define NG_CHAR_BARRY 0x15u
#define NG_CHAR_NATALIA 0x18u
#define NG_PISTOL 0x102u
#define NG_BONUS_PISTOL 1u      /* the bonus bit that keeps 0x102 with her */

/* which of two players is the one the mod arms: Moira next to Claire, Natalia next to Barry; -1 none */
static inline int ng_support_of(unsigned char0, unsigned char1)
{
#ifndef NG_MODEL_BEFORE_ARMED
    if (char0 == NG_CHAR_NATALIA && char1 == NG_CHAR_BARRY) return 0;
    if (char1 == NG_CHAR_NATALIA && char0 == NG_CHAR_BARRY) return 1;
#endif
    return mg_moira_of(char0, char1);
}

static inline int ng_armed_char(unsigned chr)
{
#ifndef NG_MODEL_BEFORE_ARMED
    if (chr == NG_CHAR_NATALIA) return 1;
#endif
    return chr == MG_CHAR_MOIRA;
}

/* the gun for `chr` when the rules of moiraguns_logic.h picked `item`: Natalia's handgun is always her own */
static inline uint32_t ng_item_for(unsigned chr, uint32_t item)
{
    return chr == NG_CHAR_NATALIA && mg_category(item) == MG_CAT_HANDGUN ? NG_PISTOL : item;
}

/* her own pistol never runs out: no ammunition comes with it */
static inline int ng_wants_ammo(uint32_t item) { return item != NG_PISTOL; }

/* the game asks for a bonus: her pistol counts as unlocked while the support guns are on (nothing is written to the save) */
static inline int ng_bonus(int stock, unsigned bit, int guns_on)
{
#ifdef NG_MODEL_BEFORE_KEEP
    (void)bit, (void)guns_on;
    return stock;
#else
    return stock || (bit == NG_BONUS_PISTOL && guns_on);
#endif
}

/* The second weapon key gives Natalia the brick, never a gun. With a gun in that place: the gun, unless it is already out and there is a brick to go back to. */
static inline int ng_key2_gun(int gun_there, int gun_in_hand, int brick)
{
#ifdef NG_MODEL_BEFORE_KEY2
    (void)gun_there, (void)gun_in_hand, (void)brick;
    return 0;
#else
    return gun_there && !(gun_in_hand && brick);
#endif
}

/* Moira's lantern must not push a drawn gun out of her hand; Natalia's point is the finger itself, so it always may */
static inline int ng_keeps_gun(unsigned chr) { return chr == MG_CHAR_MOIRA; }

/* with one of the partner's kinds of gun on her (0x102 is played by her own banks) take his bank, only into an empty entry of the same table */
static inline int ng_bank_due(uint32_t gun, uint32_t her_vt, uint32_t his_vt, uint32_t hers, uint32_t his) { return mg_category(gun) && gun != NG_PISTOL && her_vt && her_vt == his_vt && !hers && his; }

#endif
