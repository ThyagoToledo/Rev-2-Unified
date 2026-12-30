/* objsync_logic.h: the pure part of the object sync of stage 10 (gaps G1-G4 of the Episode 1 maps), so tests/test_objsync.c can replay it without a game.
 *
 * G1  co-op set models (uSmDoorCoop / uSmShutterCoop / uSmPairCoop, all uSmCoopBase): a human's press is replayed on the other PC for the presser's puppet. Static facts (notes\objsync.md 2):
 *     the action tables (vtable +0x138 table, +0x13C count 7) are the same for the three classes: 0 Closed / Wait, 1 SyncPostion, 2 LoadWait, 3 Opening (door: 4 NpcAction), so a press is the change
 *     0 -> 1 for every one of them; the stock press handler FUN_0074F9E0(set model, slot) writes +0x4230[slot] = 1, calls the virtual +0x1F4 (the shutter's resets its opening side +0x43C4), picks the
 *     type 1 (4 only for the door with an AI partner) and calls Act +0x170. The partner check FUN_007548A0 (from the SyncPostion start 0x74DF60) refuses while mAccessType +0x43A4 == 1.
 * G2  movable set models (uSmMoveBox family): push boxes uSmPress (uSm1805 in 101 / 151: actions 0 Wait, 1..4 Press with a direction), carried objects uSmInteractive (uSm1160 holdable boxes, uSm1814 /
 *     uSm1928 bricks: 0 Wait, 1 Pickup, 2 / 3 / 5 Break, 4 Broken). Their action change must not be replayed with ChangeAction (the Press start 0x7DBCF0 calls the actor's +0x36C: the actor is 0 in a bare
 *     ChangeAction); their position is mirrored instead (PROP): the PC whose human is the action's actor sends, the other PC writes the transform.
 * G3  scenario flags 300..511 of the current area and the EpisodeFlags (global flags 99000 + n, the box checkers of 101 write [2] and [3]) are scanned as bit words.
 * G4  a flag that rose inside the quiet window after a load is carried by one digest at the end of the window; a digest of another area waits up to OS_PEND_MS for this PC's area to match.
 *
 * Build the model of the release-020 behaviour with -DOS_MODEL_RELEASE020: tests/test_objsync.c must FAIL with it (tests/build.sh checks that), i.e. the checks describe what the old code did not do. */
#ifndef OBJSYNC_LOGIC_H
#define OBJSYNC_LOGIC_H

#include <math.h>
#include <stdint.h>
#include <string.h>

/* ---------------------------------------------------------------- class kinds */
enum os_kind {
    OS_PLAIN = 0,      /* door, locker, lever, ...: the DOOR action mirror as before */
    OS_COOP_DOOR,      /* uSmDoorCoop (sm0402): press replay, proven on the pair (stage 6f) */
    OS_COOP_SHUTTER,   /* uSmShutterCoop (sm0418): the co-op shutters of the stage borders */
    OS_COOP_PAIR,      /* uSmPairCoop: two-person slides, boosts */
    OS_COOP_OTHER,     /* other uSmCoopBase / uSmCoopDemo classes */
    OS_MOVE_PRESS,     /* uSmPress (push boxes) */
    OS_MOVE_CARRY,     /* uSmInteractive (holdable boxes, bricks) */
    OS_MOVE_OTHER,     /* another uSmMoveBox class */
    OS_SCRIPTED        /* the finale helicopters (uSmLastHelicopter, uSmSoftEventHeli*): moved by the stage's own script and mover units, never mirrored (live allepP16 / P20: replaying their actions killed the game at stage 454) */
    ,OS_LEVER_OP       /* 0.3.2 (pair run g032g4g): levers whose pull / push-back actions (1 OnMove, 3 OffMove) dereference the pulling character without a null check: uSm1840 (a uSmLever: exe+3c4179, `class id & 0xfff == 0x840`) and the uSmLeverOnOff family (exe 0x7c8950 / 0x7c8820); the receiver plays only the end poses (0 Off, 2 On, 4 OnReturn) */
    ,OS_BOARD_OP       /* 0.3.2 audit: uSmBarBoard (the planks across doors): its Break start (0x743130) calls the operator's ChangeAction through a pointer that is null on the receiver: only that class is skipped (OS_BOARD_BREAK) */
    ,OS_ROCK_OP        /* 0.3.2 audit: uSmDrilledRock: Breaking (1, 0x786D00) and Cancel (3, 0x786DC0) read the operator (+0x24) with no null check: 1 and 3 are skipped; Wait (0) and Broken (2) are replayed */
    ,OS_REMODEL_OP     /* 0.3.6 (issues #2 / #3 of the public repo, real logs of #1): uSmRemodelTable = the weapon bench (uSm1857 (100,9,0) ...): its Remodel action (1, cSmRemodelTableAction Start 0x7FF910) takes the user from action+0xC and, with the game's own net session off (our co-op), calls the player-number getter 0x6FCDB0 on it with no null check: a bare ChangeAction on the other PC crashed the guest (AV exe+2fcdb0, read 0x790C, 12 ms after `DOOR applied`). The bench screen is each human's own: never sent, never replayed */
    ,OS_DOOR_BREAK_OP  /* Wave 7 (live_ep1_crash_2026-12-28): uSm0140 iron-plate door action 5 (force/break, sm0000PlA/cam) crashed with AV exe+37c915 (read 0, eax=0 esi=0, 3 ms after DOOR applied) without a user actor */
};

/* a whole class name in the chain text of classes_name ("vtable exe+.., DTI ..: uSm0418(43d0) : uSmShutterCoop(43d0) : ..."): the name is followed by '(' */
static int os_has_class(const char *chain, const char *name)
{
    size_t n = strlen(name);
    for (const char *p = chain; (p = strstr(p, name)) != NULL; p += n) {
        int start = p == chain || p[-1] == ' ' || p[-1] == ':';
        if (start && p[n] == '(') return 1;
    }
    return 0;
}

static int os_kind_of(const char *chain)
{
    if (!chain) return OS_PLAIN;
    const char *p = strstr(chain, ": ");
    p = p ? p + 2 : chain;
#ifndef OS_MODEL_BEFORE_HELI
    if (os_has_class(p, "uSmLastHelicopter") || strstr(p, "uSmSoftEventHeli")) return OS_SCRIPTED;
#endif
#ifndef OS_MODEL_BEFORE_LEVER
    if (os_has_class(p, "uSm1840") || os_has_class(p, "uSmLeverOnOff")) return OS_LEVER_OP;
#endif
#ifndef OS_MODEL_BEFORE_OPS
    if (os_has_class(p, "uSmBarBoard")) return OS_BOARD_OP;
    if (os_has_class(p, "uSmDrilledRock")) return OS_ROCK_OP;
#endif
#ifndef OS_MODEL_BEFORE_REMODEL
    if (os_has_class(p, "uSmRemodelTable")) return OS_REMODEL_OP;
#endif
#ifndef OS_MODEL_BEFORE_DOOR140
    if (os_has_class(p, "uSm0140")) return OS_DOOR_BREAK_OP;
#endif
    if (os_has_class(p, "uSmDoorCoop")) return OS_COOP_DOOR;
    if (os_has_class(p, "uSmShutterCoop")) return OS_COOP_SHUTTER;
    if (os_has_class(p, "uSmPairCoop")) return OS_COOP_PAIR;
    if (strstr(p, "Coop")) return OS_COOP_OTHER;   /* the old rule of door.inc: any class name with "Coop" */
#ifdef OS_MODEL_RELEASE020
    return OS_PLAIN;
#else
    if (os_has_class(p, "uSmPress")) return OS_MOVE_PRESS;
    if (os_has_class(p, "uSmInteractive")) return OS_MOVE_CARRY;
    if (os_has_class(p, "uSmMoveBox")) return OS_MOVE_OTHER;
    return OS_PLAIN;
#endif
}

static int os_is_coop(int k) { return k >= OS_COOP_DOOR && k <= OS_COOP_OTHER; }
static int os_is_move(int k) { return k >= OS_MOVE_PRESS && k <= OS_MOVE_OTHER; }

/* ---------------------------------------------------------------- DOOR action mirror policy */
enum os_actor { OS_ACT_NONE = 0, OS_ACT_LOCAL = 1, OS_ACT_REMOTE = 2 };   /* who is the actor of the set model's current action instance (+0x1A68 -> +0xC) */

static int os_carry_break_act(int act) { return act == 2 || act == 3 || act == 4 || act == 5; }   /* uSmInteractive: Break (2, 3, 5) and Broken (4) need no actor (starts 0x7D29B0 / 0x7D2A30) */

/* the sender's scan saw the action id of a set model change: send DOOR? (coop_mode = `net w doors coop`, 0 = co-op set models are not mirrored) */
static int os_door_send(int kind, int act, int actor, int coop_mode)
{
    if (kind == OS_SCRIPTED || kind == OS_REMODEL_OP) return 0;   /* OS_REMODEL_OP: the weapon bench is each human's own screen (0.3.6) */
    if (os_is_coop(kind)) {
        if (!coop_mode) return 0;
#ifdef OS_MODEL_RELEASE020
        (void)actor;
        return 1;
#else
        return actor != OS_ACT_REMOTE;   /* the actor is the partner's puppet: this change is our own replay of the partner's press (the echo) */
#endif
    }
#ifndef OS_MODEL_RELEASE020
    if (kind == OS_MOVE_CARRY) return os_carry_break_act(act) && actor != OS_ACT_REMOTE;
    if (os_is_move(kind)) return 0;
#endif
    (void)act, (void)actor;
    return 1;
}

/* uSmBarBoard's one action table (exe+12e1850, shared by uSm1826): 0..3 Wait, 4 Break, 5..7 BreakFinish, 8 Broken */
#define OS_BOARD_BREAK 4

/* the receiver got DOOR for a set model that is not co-op: apply it with ChangeAction(act, 1, 0, -1, 0)? (local_actor: the actor of this PC's copy) */
static int os_door_apply(int kind, int act, int local_actor)
{
    if (kind == OS_SCRIPTED || kind == OS_REMODEL_OP) return 0;   /* OS_REMODEL_OP (0.3.6): neither the use (1) nor the return to waiting (0) of the bench: a bare ChangeAction has no user and crashed the partner, and a `0` would end the screen this PC's own human may have open */
    if (kind == OS_LEVER_OP) return act != 1 && act != 3;   /* 0.3.2: the pull (1) and the push-back (3) need the puller's character on this PC (a bare ChangeAction crashed the host: AV exe+3c4179, g032g4g); the end poses need none (decompiled starts 0x7c3f00 / 0x7c4040 / 0x7c41f0, OnOff 0x7c87b0 / 0x7c8900 / 0x7c8a20) */
#ifndef OS_MODEL_BEFORE_BOARD_BREAK
    if (kind == OS_BOARD_OP) return act != OS_BOARD_BREAK;   /* Wait 0..3 / BreakFinish 5..7 / Broken 8 need no character (starts 0x7433E0 / 0x743290 / 0x743330) */
#else
    if (kind == OS_BOARD_OP) return act != 1;
#endif
    if (kind == OS_ROCK_OP) return act != 1 && act != 3;   /* 0.3.2 audit: Breaking 1 / Cancel 3 need the operator; Wait 0 (0x786DF0, its helper 0x787F40 checks for null) / Broken 2 (0x786D70) need none */
    if (kind == OS_DOOR_BREAK_OP) return act != 5;   /* Wave 7: uSm0140 force/break action 5 needs the operating actor; skip bare ChangeAction(5) */
#ifndef OS_MODEL_RELEASE020
    if (kind == OS_MOVE_CARRY) return os_carry_break_act(act) && local_actor != OS_ACT_LOCAL;
    if (os_is_move(kind)) return 0;
#endif
    (void)kind, (void)act, (void)local_actor;
    return 1;
}

/* Wave 8 systemic fail-closed allowlist for bare ChangeAction(o, act, 1, 0, -1, 0) with actor == NULL.
 * Live crashes (uSm1857 #2/#3, uSm0140 W7, uSm4005 W8 read 0x790C ecx=0) proved unknown uSm* classes
 * cannot be replayed safely even with 3-entry .arc files. Only live-proven class/action pairs pass. */
static int os_plain_allow(const char *chain, int act)
{
#ifdef OS_MODEL_BEFORE_ALLOWLIST
    (void)chain, (void)act;
    return 1;
#else
    if (!chain) return 0;
    const char *p = strstr(chain, ": ");
    p = p ? p + 2 : chain;
    if (os_has_class(p, "uSm0453")) return act >= 0 && act <= 18;
    if (os_has_class(p, "uSm1873")) return act == 0 || act == 1;
    if (os_has_class(p, "uSm1851") || os_has_class(p, "uSm1810")) return act == 0 || act == 1 || act == 2;
    if (os_has_class(p, "uSm1880") || os_has_class(p, "uSm0140") || os_has_class(p, "uSm8610")) return act == 2;
    return 0; /* fail-closed: skip unknown uSm* (incl. uSm4005) */
#endif
}

/* Rule by ACTION CLASS (DTI of the entry in the set model's own action table), for the set models the list above does not name. cSmDoorAct_OpenHand accepts a null actor (start 0x77B600 tests it;
 * the update 0x77C770 plays the opening itself and ends in action 2); cSmDoorAct_Wait 2 is the open pose. OpenKick (0x156CFA4) is NOT safe (AV exe+37c915 without an actor). */
#define OS_DTI_OPEN_HAND 0x156CEC0u
#define OS_DTI_DOOR_WAIT 0x156CFC4u
static int os_act_is_open_hand(int act) { return act == 4 || act == 13 || act == 14 || act == 17; }
/* SmWoodBoxActBreak (uSm1420 / uSm1430 / uSmWoodBox) is safe without an actor: its start 0x803380, update 0x800CC0 and the box's vtable calls read only the owner. The start drops the
 * item unless bit 1 of +0x4530 is set, and it runs a frame after ChangeAction, so the bit is left set: the box is removed and re-reads +0x4530 from the layout when it is created again */
#define OS_DTI_BOX_BREAK 0x1576D08u
#define OS_BOX_NO_DROP 2u
/* a box this PC already broke (or is about to: its Wait update breaks it on bit 31 of +0x37B8) is not broken again */
static int os_box_stale(unsigned dti, int local_act, unsigned flags37b8) { return dti == OS_DTI_BOX_BREAK && (local_act == 1 || (flags37b8 & 0x80000000u)); }

/* Drawers and cabinets that hold an item (uSmTreasureBox: uSm1440 / 1795 / 1796, uSmOpenShelf: uSm1710). Their Open (action 1) needs no actor: the starts 0x814FA0 (tests it, and gives
 * out the item) and 0x815730 (never reads it) and the updates 0x815390 / 0x8157D0 read only the owner. The drawer waits with its motion for byte +0x1A61, which the opening player's
 * event sets when the hand reaches it: nobody does on a copy without an actor, so the replay sets it. Playtest 2026-12-29 18:29:19: skipped, the player here had to open it again */
#define OS_DTI_DRAWER_OPEN 0x1577FE8u
#define OS_DTI_SHELF_OPEN 0x1578050u
#define OS_DRAWER_HAND_MS 1000u
#define OS_DRAWER_HAND 0x1A61u
static int os_drawer_stale(unsigned dti, int local_act) { return (dti == OS_DTI_DRAWER_OPEN || dti == OS_DTI_SHELF_OPEN) && local_act != 0; }
/* the start runs a frame after ChangeAction and clears the byte: it is set at the next scans, until the motion runs (state of the action instance != 0) */
static int os_drawer_hand(unsigned rp_t, int local_act, int state, int hand, unsigned now) { return rp_t != 0 && local_act == 1 && state == 0 && !hand && now - rp_t < OS_DRAWER_HAND_MS; }

/* Which way a door swings is bit 0 of +0x37B8, set when the opening starts from the side its actor stands on. The PC of the player who opens it knows the bit; the other one worked it
 * out from where it shows that player (playtest 2026-12-29: a door swung against the player's hand). The DOOR event of an opening carries it after the 31-byte tail: 'S', 0 / 1 */
#define OS_SIDE_MAGIC 0x53u
#define OS_SIDE_OFF 31u
#define OS_SIDE_LEN 33u
static unsigned os_side_enc(unsigned char *body, unsigned len, unsigned cap, int opening, int started, unsigned flags37b8)
{
#ifdef OS_MODEL_BEFORE_SIDE
    (void)body, (void)cap, (void)opening, (void)started, (void)flags37b8;
    return len;
#else
    if (!opening || !started || len > OS_SIDE_OFF || cap < OS_SIDE_LEN) return len;   /* not started: the bit is still the last opening's */
    body[OS_SIDE_OFF] = OS_SIDE_MAGIC, body[OS_SIDE_OFF + 1] = (unsigned char)(flags37b8 & 1u);
    return OS_SIDE_LEN;
#endif
}
static int os_side_dec(const unsigned char *body, unsigned len)   /* -1 = not in the event (an older partner, a snapshot) */
{
    if (len != OS_SIDE_LEN || body[OS_SIDE_OFF] != OS_SIDE_MAGIC || body[OS_SIDE_OFF + 1] > 1) return -1;
    return body[OS_SIDE_OFF + 1];
}

/* The prison's way out (stage 101), playtest 2026-12-30: each PC had to do it alone. Safe without an actor, read in the exe:
 * uSmValve Broken 2 (start 0x81CC30, update 0x81CD70: owner only; the turn 1 waits for the player's motion and is not replayed), uSmBladeStatue Break 4 (0x745580 / 0x745A60: owner only),
 * uSmFlameStatue Move 1 (0x79CB80 tests the actor; like the drawer it waits for the hand, byte +0x4360; its end 0x79C920 flips bit 1 of +0x37B8 = the fire). */
#define OS_DTI_VALVE_BROKEN 0x1578420u
#define OS_DTI_BLADE_BREAK 0x156A464u
#define OS_DTI_FLAME_MOVE 0x1570364u
#define OS_FLAME_HAND 0x4360u
static int os_prison_stale(unsigned dti, int local_act)
{
    if (dti == OS_DTI_VALVE_BROKEN || dti == OS_DTI_FLAME_MOVE) return local_act != 0;   /* being used or done by the player here */
    return dti == OS_DTI_BLADE_BREAK && local_act >= 4;   /* broken, or 5: it holds a player in its death scene */
}
/* the move flips the fire, so the event says whether it burned before: a pull both players did, or one that is already in, must not flip it back */
#define OS_FLAME_MAGIC 0x46u
static unsigned os_flame_enc(unsigned char *body, unsigned len, unsigned cap, unsigned flags37b8)
{
    if (len > OS_SIDE_OFF || cap < OS_SIDE_LEN) return len;
    body[OS_SIDE_OFF] = OS_FLAME_MAGIC, body[OS_SIDE_OFF + 1] = (unsigned char)((flags37b8 >> 1) & 1u);
    return OS_SIDE_LEN;
}
static int os_flame_dec(const unsigned char *body, unsigned len)   /* -1 = not in the event */
{
    if (len != OS_SIDE_LEN || body[OS_SIDE_OFF] != OS_FLAME_MAGIC || body[OS_SIDE_OFF + 1] > 1) return -1;
    return body[OS_SIDE_OFF + 1];
}
static int os_flame_done(int before, unsigned flags37b8)
{
#ifdef OS_MODEL_BEFORE_FLAME_STATE
    (void)before, (void)flags37b8;
    return 0;
#else
    return before >= 0 && (unsigned)before != ((flags37b8 >> 1) & 1u);
#endif
}

/* a skipped action is worth a line only when this copy is not already in that state (playtest 2026-12-30: 80 lines, most of them no difference, were spent before the prison).
 * lines = written since the area was loaded */
#define OS_SKIP_LINES 80u
static int os_skip_log(int local_act, int act, unsigned lines)
{
#ifdef OS_MODEL_BEFORE_SKIPLOG
    (void)local_act, (void)act;
    return lines < OS_SKIP_LINES;
#else
    return local_act != act && lines < OS_SKIP_LINES;
#endif
}

static int os_act_class_allow(unsigned dti, int act)
{
#ifdef OS_MODEL_BEFORE_ACTCLASS
    (void)dti, (void)act;
    return 0;
#else
    if (dti == OS_DTI_OPEN_HAND) return os_act_is_open_hand(act);
    if (dti == OS_DTI_DOOR_WAIT) return act == 2;
#ifndef OS_MODEL_BEFORE_BOXBREAK
    if (dti == OS_DTI_BOX_BREAK) return act == 1;
#endif
#ifndef OS_MODEL_BEFORE_DRAWER
    if (dti == OS_DTI_DRAWER_OPEN || dti == OS_DTI_SHELF_OPEN) return act == 1;
#endif
#ifndef OS_MODEL_BEFORE_PRISON
    if (dti == OS_DTI_VALVE_BROKEN) return act == 2;
    if (dti == OS_DTI_BLADE_BREAK) return act == 4;
    if (dti == OS_DTI_FLAME_MOVE) return act == 1;
#endif
    return 0;
#endif
}

/* A kicked door (cSmDoorAct_OpenKick, 5 / 15 / 16) was skipped here, because it crashes without its actor (0x77C915), and only its end pose 2 came a second later: the partner saw a
 * closed door jump open while the character had long finished the kick. The engine itself answers a kick with the opening by hand on doors that cannot be kicked (0x77B7C2:
 * bit 20 of +0x4350 -> ChangeAction 4), and that one needs no actor: played instead. dti_of_4 = the class of entry 4 of this door's table */
#define OS_DTI_OPEN_KICK 0x156CFA4u
static int os_act_is_open_kick(int act) { return act == 5 || act == 15 || act == 16; }
static int os_kick_act(unsigned dti, unsigned dti_of_4, int act)
{
#ifdef OS_MODEL_BEFORE_KICK
    (void)dti, (void)dti_of_4;
    return act;
#else
    return dti == OS_DTI_OPEN_KICK && os_act_is_open_kick(act) && dti_of_4 == OS_DTI_OPEN_HAND ? 4 : act;
#endif
}
/* The open pose (2) that arrives while this copy is still opening cut the motion: a kick takes the owner half the time of our opening, and a late packet did the same to an opening by
 * hand. OpenHand ends in the pose by itself (0x77C7A6): nothing to do */
#define OS_OPEN_ECHO_MS 6000u   /* the longest an opening may take; after it the partner's pose is applied as before */
static int os_open_running(int act, int local_act, unsigned rp_t, unsigned now)   /* rp_t = when this copy's opening was replayed for the partner (0 = it is not a replay) */
{
#ifdef OS_MODEL_BEFORE_KICK
    (void)act, (void)local_act, (void)rp_t, (void)now;
    return 0;
#else
    return rp_t != 0 && act == 2 && os_act_is_open_hand(local_act) && now - rp_t < OS_OPEN_ECHO_MS;
#endif
}
/* the end of an opening that was the partner's is not news for them (they may have closed the door since) */
static int os_open_echo(int prev, int act, unsigned rp_t, unsigned now)
{
#ifdef OS_MODEL_BEFORE_KICK
    (void)prev, (void)act, (void)rp_t, (void)now;
    return 0;
#else
    return rp_t != 0 && act == 2 && os_act_is_open_hand(prev) && now - rp_t < OS_OPEN_ECHO_MS;
#endif
}

/* an opening that arrives at a copy already open / opening would close the door and open it again */
static int os_open_stale(unsigned dti, int local_act) { return dti == OS_DTI_OPEN_HAND && (local_act == 2 || os_act_is_open_hand(local_act)); }

/* uSmWindow's table (exe+1335f78): 0 Wait, 1 Break, 2 cSmWindowAction, 3 Broken, 4 Crack. Break lasts one frame, so the sender reports 2, the base class, which draws nothing: on a pane
 * still whole (Wait / Crack, +0x4358 == 0) the receiver runs Break instead (start 0x7A4420 reads no actor; its update goes to 2). */
#define OS_DTI_WINDOW_BREAK 0x1570D7Cu
static int os_window_act(unsigned dti_of_1, int act, int local_act, int broke)
{
#ifdef OS_MODEL_BEFORE_WINDOW
    (void)dti_of_1, (void)local_act, (void)broke;
    return act;
#else
    return dti_of_1 == OS_DTI_WINDOW_BREAK && act == 2 && (local_act == 0 || local_act == 4) && !broke ? 1 : act;
#endif
}
/* the replayed Break ends in 2 by itself a frame later: that step is not sent back */
static int os_window_echo(int replayed, int prev, int act) { return replayed && prev == 1 && act == 2; }

static int os_door_apply_safe(const char *chain, int kind, int act, int local_actor)
{
    if (!os_door_apply(kind, act, local_actor)) return 0;
    if (kind == OS_PLAIN || kind == OS_DOOR_BREAK_OP) return os_plain_allow(chain, act);
    return 1;
}

/* the scan saw a co-op set model go to act; rp_t = when this PC replayed the partner's press on it (0 = never), actor as in os_door_send. Pair run osPB 2026-11-07 07:22:56
 * (copy 1, the north shutter (151,160,102), `work\runs\20261107-070911-osPB\n100\rev2_coop.log` 641-644): the replay set the action id 0 -> 1 but made no new action instance
 * (smtrace: no +1A68 / act+C change; the presser's puppet stood far away, both humans dead), so the instance's actor was not the puppet and the actor rule let the scan send the
 * replay's own 0 -> 1 back (the partner's copy refused it only because it was busy). Within OS_ECHO_MS of a replay the press transition (-> 1) without a LOCAL actor is ours.
 * -DOS_MODEL_BEFORE_OSPB = the logic before this rule (tests/build.sh checks that test_objsync fails with it). */
#define OS_ECHO_MS 2000u
static int os_replay_echo(int kind, int act, int actor, unsigned rp_t, unsigned now)
{
#if defined(OS_MODEL_RELEASE020) || defined(OS_MODEL_BEFORE_OSPB)
    (void)kind, (void)act, (void)actor, (void)rp_t, (void)now;
    return 0;
#else
    return os_is_coop(kind) && act == 1 && actor != OS_ACT_LOCAL && rp_t != 0 && now - rp_t < OS_ECHO_MS;
#endif
}

/* ---------------------------------------------------------------- co-op press replay */
enum os_replay { OS_RP_SKIP_NOTPRESS = 0, OS_RP_SKIP_NOPRESSER, OS_RP_SKIP_BUSY, OS_RP_ACT, OS_RP_FULL };
#define OS_PRESS_ACT 1   /* SyncPostion: the action a press puts every co-op class in (action tables 0x12E8810, 0x12F02D0, 0x12EF208) */

/* act = the sender's new action, local_act = this PC's copy (0 = waiting), presser_ok = the presser's puppet exists here and is not this PC's human, mode = `net w doors coop` (2 default, 3 = full press for all) */
static int os_coop_plan(int kind, int act, int local_act, int presser_ok, int mode)
{
    if (act != OS_PRESS_ACT) return OS_RP_SKIP_NOTPRESS;
    if (!presser_ok) return OS_RP_SKIP_NOPRESSER;
    if (local_act != 0) return OS_RP_SKIP_BUSY;   /* out of the waiting action: this PC's own press or chain runs (6f: a second press cancelled the chain) */
#ifdef OS_MODEL_RELEASE020
    (void)kind, (void)mode;
    return OS_RP_ACT;
#else
    if (mode >= 3) return OS_RP_FULL;
    return kind == OS_COOP_SHUTTER || kind == OS_COOP_PAIR ? OS_RP_FULL : OS_RP_ACT;   /* the door keeps the call proven in 6f (Act only) */
#endif
}

/* mAccessType (+0x43A4) of this PC's copy: 1 = "NG" (SmCoopAccess(1) of the FSM) makes the partner check refuse the replayed press although the presser's PC accepted it */
static int os_access_override(int access, int enabled)
{
#ifdef OS_MODEL_RELEASE020
    (void)access, (void)enabled;
    return 0;
#else
    return enabled && access == 1;
#endif
}
#define OS_ACCESS_HOLD_MS 2000u
/* restore the overridden value once the copy left its waiting action (the partner check of the SyncPostion start has run) or after OS_ACCESS_HOLD_MS */
static int os_access_restore_due(unsigned since, unsigned now, int local_act) { return local_act != 0 || now - since >= OS_ACCESS_HOLD_MS; }

/* a co-op event for a layout id that is not active here (a border shutter has one layout id per stage list: (153,160,0) = (151,160,135)): another co-op set model of the same kind this close is the same shutter */
#define OS_ALIAS_DIST 150.0f
static int os_alias_ok(int kind_sent, int kind_here, float dx, float dy, float dz)
{
#ifdef OS_MODEL_RELEASE020
    (void)kind_sent, (void)kind_here, (void)dx, (void)dy, (void)dz;
    return 0;
#else
    return os_is_coop(kind_sent) && kind_sent == kind_here && dx * dx + dy * dy + dz * dz <= OS_ALIAS_DIST * OS_ALIAS_DIST;
#endif
}

/* ---------------------------------------------------------------- PROP: transforms of movable set models */
typedef struct { float p[3], q[4]; } os_xf_t;   /* position +0x40..+0x48, rotation quaternion +0x50..+0x5C */
#define OS_EPS_POS 1.0f          /* units: below this a change is noise */
#define OS_EPS_ROT 0.0005f       /* 1 - |dot| of the quaternions */
#define OS_PROP_MS 100u          /* at most 10 samples per second and object */
#define OS_SETTLE_MS 2000u       /* after the local actor let go: the push end snaps the box to the ground (FUN_007DFD20), keep sending the changes, then one final REST */
#define OS_REMOTE_MS 2000u       /* a remote sample makes the remote PC the owner this long (this PC's scan stays silent) */
enum os_prop_flags { OS_PF_MOVE = 1, OS_PF_REST = 2, OS_PF_FINAL = 4 };
enum os_owner { OS_OWN_NONE = 0, OS_OWN_LOCAL = 1, OS_OWN_REMOTE = 2 };

/* ---- the glide of a received transform: the samples come at most every OS_PROP_MS, written as they come the object jumps. Between them the shown transform moves from where it is to
 * the sample (position linear, rotation by the shortest arc), and the last step is exactly the sample */
#define OS_GLIDE_MS (OS_PROP_MS + 25u)   /* a little over the sample period: the object does not stop between two samples */
#define OS_GLIDE_SNAP 300.0f             /* farther than this is a placement, not a movement */
typedef struct {
    os_xf_t from, to, shown;
    unsigned t0, obj;             /* obj: the object it was started on (the caller's) */
    unsigned char on, have, rest;
} os_glide_t;

/* a new sample `to`; cur = the object's transform now. 1 = write `to` at once (the first sample, or a jump); 0 = the glide runs (os_glide_step) */
static int os_glide_aim(os_glide_t *g, const os_xf_t *cur, const os_xf_t *to, unsigned now, int rest)
{
#ifdef OS_MODEL_BEFORE_GLIDE
    (void)g, (void)cur, (void)to, (void)now, (void)rest;
    return 1;
#else
    os_xf_t from = g->on ? g->shown : *cur;
    float dx = to->p[0] - from.p[0], dy = to->p[1] - from.p[1], dz = to->p[2] - from.p[2];
    int snap = !g->have || !(dx * dx + dy * dy + dz * dz <= OS_GLIDE_SNAP * OS_GLIDE_SNAP);
    g->have = 1, g->rest = (unsigned char)(rest != 0), g->to = *to, g->t0 = now;
    g->from = g->shown = snap ? *to : from;
    g->on = (unsigned char)!snap;
    return snap;
#endif
}

/* the transform to show now: 0 = no glide, 1 = on the way, 2 = arrived (*out is exactly the sample, the glide ends) */
static int os_glide_step(os_glide_t *g, unsigned now, os_xf_t *out)
{
    if (!g->on) return 0;
    unsigned el = now - g->t0;
    if (el >= OS_GLIDE_MS) {
        *out = g->shown = g->to, g->on = 0;
        return 2;
    }
    float f = (float)el / (float)OS_GLIDE_MS, dot = 0.0f, len = 0.0f;
    for (int i = 0; i < 3; i++) out->p[i] = g->from.p[i] + (g->to.p[i] - g->from.p[i]) * f;
    for (int i = 0; i < 4; i++) dot += g->from.q[i] * g->to.q[i];
    float s = dot < 0.0f ? -1.0f : 1.0f;   /* q and -q are the same rotation: take the short way */
    for (int i = 0; i < 4; i++) out->q[i] = g->from.q[i] + (s * g->to.q[i] - g->from.q[i]) * f, len += out->q[i] * out->q[i];
    if (len > 1e-6f) {
        len = sqrtf(len);
        for (int i = 0; i < 4; i++) out->q[i] /= len;
    } else
        memcpy(out->q, g->to.q, sizeof out->q);
    g->shown = *out;
    return 1;
}

typedef struct {
    os_xf_t base;                 /* last sent / applied / learned transform */
    os_glide_t glide;             /* the received sample on its way (os_glide_tick) */
    unsigned last_tx, own_until, rx_until;
    unsigned short seq_tx, seq_rx;
    unsigned char owner, have_rx, final_due;
} os_prop_t;

static float os_absf(float v) { return v < 0 ? -v : v; }

static int os_xf_moved(const os_xf_t *a, const os_xf_t *b)
{
    float dx = a->p[0] - b->p[0], dy = a->p[1] - b->p[1], dz = a->p[2] - b->p[2];
    if (dx * dx + dy * dy + dz * dz > OS_EPS_POS * OS_EPS_POS) return 1;
    float dot = a->q[0] * b->q[0] + a->q[1] * b->q[1] + a->q[2] * b->q[2] + a->q[3] * b->q[3];
    return 1.0f - os_absf(dot) > OS_EPS_ROT;
}

static void os_prop_learn(os_prop_t *e, const os_xf_t *cur)
{
    memset(e, 0, sizeof *e);
    e->base = *cur;
}

/* one scan of one learned object; actor = who acts on it (OS_ACT_*); returns the flags of a sample to send (0 = none); the caller sends e->base with seq e->seq_tx */
static int os_prop_tick(os_prop_t *e, const os_xf_t *cur, int actor, unsigned now)
{
#ifdef OS_MODEL_RELEASE020
    (void)e, (void)cur, (void)actor, (void)now;
    return 0;
#else
    int moved = os_xf_moved(cur, &e->base);
    if (actor == OS_ACT_LOCAL) {
        e->owner = OS_OWN_LOCAL, e->own_until = now + OS_SETTLE_MS, e->final_due = 1;
        if (moved && now - e->last_tx >= OS_PROP_MS) {
            e->base = *cur, e->last_tx = now, e->seq_tx++;
            return OS_PF_MOVE;
        }
        return 0;
    }
    if (e->owner == OS_OWN_LOCAL) {
        if ((int)(now - e->own_until) < 0) {
            if (moved && now - e->last_tx >= OS_PROP_MS) {
                e->base = *cur, e->last_tx = now, e->seq_tx++;
                return OS_PF_REST;
            }
            return 0;
        }
        e->owner = OS_OWN_NONE;
        if (e->final_due) {
            e->final_due = 0;
            e->base = *cur, e->last_tx = now, e->seq_tx++;
            return OS_PF_REST | OS_PF_FINAL;
        }
        return 0;
    }
    if (e->owner == OS_OWN_REMOTE && (int)(now - e->rx_until) >= 0) e->owner = OS_OWN_NONE;
    if (moved) e->base = *cur;   /* the story / the engine moved it on this PC too (both PCs run it), or the last remote sample settled: nothing to send */
    return 0;
#endif
}

/* sequence numbers wrap: newer = within half the range ahead */
static int os_seq_newer(unsigned short a, unsigned short b) { return (short)(a - b) > 0; }

/* the receiver got a sample: apply it to this PC's copy? local_actor = the actor of this PC's copy */
static int os_prop_accept(os_prop_t *e, unsigned short seq, int local_actor, unsigned now)
{
#ifdef OS_MODEL_RELEASE020
    (void)e, (void)seq, (void)local_actor, (void)now;
    return 0;
#else
    if (local_actor == OS_ACT_LOCAL || e->owner == OS_OWN_LOCAL) return 0;   /* this PC's human holds / pushes it, or just let go: its own state wins here (both PCs keep their own until one lets go) */
    if (e->have_rx && !os_seq_newer(seq, e->seq_rx)) return 0;
    e->have_rx = 1, e->seq_rx = seq;
    e->owner = OS_OWN_REMOTE, e->rx_until = now + OS_REMOTE_MS;
    return 1;
#endif
}

static void os_prop_applied(os_prop_t *e, const os_xf_t *xf) { e->base = *xf; }

/* Ep1 shelf ambush uSm1871 (100,14,0): inherits uSmPress (OS_MOVE_PRESS), but once
 * SF[206] rises or uSm1871 enters PressEnemy/PressDownEnemy/Return (act >= 5), the
 * scripted sequence owns its transform. Stale PROP packets must not overwrite it. */
#define OS_SHELF_A 100
#define OS_SHELF_B 14u
#define OS_SHELF_C 0u
#define OS_SHELF_SF_AMBUSH 206
#define OS_SHELF_SCRIPT_ACT 5
#define OS_SHELF_ENEMY_A 100
#define OS_SHELF_ENEMY_B 140u
#define OS_SHELF_ENEMY_C 0u
#define OS_NO_HOLDER_ESCAPE_MS 15000u
#define OS_SHELF_SF_END 207
#define OS_SHELF_SCENE_ESCAPE_MS 45000u   /* the stock shelf scene holds Moira for 21..24 s */

static int os_prop_is_shelf1871(int a, unsigned b, unsigned c)
{
    return a == OS_SHELF_A && b == OS_SHELF_B && c == OS_SHELF_C;
}

/* scene: 1 = the ambush runs (SF[206] on, SF[207] off), 0 = not, 2 = over for OS_SHELF_END_GRACE_MS and more. After it the shelf is an ordinary one again and has to be pushed the rest
 * of the way: locked by SF[206] alone, which stays on for good, it never moved again on the other PC (playtest 2026-12-29 18:38:39). Over also lifts the lock of an action 7 that waits for
 * its player's event there. */
static int os_prop_shelf_locked(int a, unsigned b, unsigned c, int local_act, int scene)
{
#if defined(OS_MODEL_RELEASE020) || defined(OS_MODEL_BEFORE_SHELF)
    (void)a, (void)b, (void)c, (void)local_act, (void)scene;
    return 0;
#else
    if (!os_prop_is_shelf1871(a, b, c)) return 0;
#ifdef OS_MODEL_BEFORE_SHELF_AFTER
    if (scene == 2) return 1;
#endif
    if (scene == 1) return 1;
    return scene != 2 && local_act >= OS_SHELF_SCRIPT_ACT;
#endif
}

/* While uSm1871 (100,14,0) is in PressEnemy (5) or PressDownEnemy (6) on the client,
 * uEm1100 (100,140,0) is driven by the local shelf sequence and must not be overwritten
 * by conflicting host WORLD updates until uSm1871 reaches Return (7/8). */
static int os_shelf_enemy_scripted(int enemy_a, unsigned enemy_b, unsigned enemy_c, int shelf_act)
{
#if defined(OS_MODEL_RELEASE020) || defined(OS_MODEL_BEFORE_SHELF)
    (void)enemy_a, (void)enemy_b, (void)enemy_c, (void)shelf_act;
    return 0;
#else
    if (enemy_a != OS_SHELF_ENEMY_A || enemy_b != OS_SHELF_ENEMY_B || enemy_c != OS_SHELF_ENEMY_C) return 0;
    return shelf_act == 5 || shelf_act == 6;
#endif
}

/* The stock turns shelf action 5 into 6 (0x7DB7F0) only when Claire passes vtable+0xE0, which refuses a remote puppet. Where she is one, the turn is repeated once per scene,
 * whatever the network role (in the measured game Moira's PC hosted). SF[237] is set by action 6 only: rising during this scene while this shelf is still in action 5, it came from the other PC. One already on when the scene
 * starts (a retried attempt) does not count: the turn would run before Claire's. *step: 0 nothing seen, 1 SF[237] seen off in this scene, 2 turned. */
#define OS_SHELF_SF_TURNED 237
#define OS_SHELF_END_GRACE_MS 5000u
typedef struct { unsigned area; int coop, sf206, sf207, sf237, act, state, me_moira, claire_puppet, zombie; } os_shelf_turn_in;
static int os_shelf_turn_step(int *step, const os_shelf_turn_in *in)
{
#ifdef OS_MODEL_BEFORE_SHELF_TURN
    (void)step, (void)in;
    return 0;
#else
    if (in->area != OS_SHELF_A || !in->sf206 || in->sf207) return *step = 0;
    if (*step == 2) return 0;
    if (!in->sf237) return *step = 1, 0;
#ifndef OS_MODEL_BEFORE_SHELF_FRESH
    if (*step != 1) return 0;
#endif
    if (!in->coop || in->act != 5 || in->state < 3 || !in->me_moira || !in->claire_puppet || !in->zombie) return 0;
    *step = 2;
    return 1;
#endif
}

/* Action 7 (Claire lifts the shelf) is asked by her own trial action (0x6DCDD0, on a motion event) and shelf moves are never replayed by DOOR, so where she is a puppet nothing guarantees it
 * comes. The partner's DOOR for this one step is only that news; SF[207] is the fallback for a partner that does not send it. Leaving 6 is also what ends Moira's pinned event. */
static int os_shelf_end_news(int a, unsigned b, unsigned c, int act)
{
#ifdef OS_MODEL_BEFORE_SHELF_END
    (void)a, (void)b, (void)c, (void)act;
    return 0;
#else
    return os_prop_is_shelf1871(a, b, c) && act == 7;
#endif
}

typedef struct { unsigned area; int coop, sf206, sf207, peer_end, act, me_moira, claire_puppet, zombie_hp; } os_shelf_end_in;
static int os_shelf_end_step(int *done, const os_shelf_end_in *in)
{
#ifdef OS_MODEL_BEFORE_SHELF_END
    (void)done, (void)in;
    return 0;
#else
    if (in->area != OS_SHELF_A || !in->sf206) return *done = 0;
    if (*done || !in->coop || in->act != 6 || !(in->peer_end || in->sf207) || !in->me_moira || !in->claire_puppet) return 0;
#ifdef OS_MODEL_BEFORE_SHELF_HP
    if (in->zombie_hp > 0) return 0;
#endif
    /* the zombie's hp here is no criterion: her real scene ends with it above zero, and this copy of it is never taken down */
    *done = 1;
    return 1;
#endif
}

/* Action 6's event puts the actor's camera in every viewport (0x4AB380) and only the end of that event gives them back: who viewport 0 shows */
enum { OS_VIEW_MINE, OS_VIEW_PARTNER, OS_VIEW_SHELF, OS_VIEW_OTHER };
static int os_view_who(unsigned cam, unsigned mine, unsigned partner, const unsigned *shelf4)
{
    if (cam && cam == mine) return OS_VIEW_MINE;
    if (cam && cam == partner) return OS_VIEW_PARTNER;
    for (int i = 0; cam && i < 4; i++)
        if (cam == shelf4[i]) return OS_VIEW_SHELF;
    return OS_VIEW_OTHER;
}
static int os_view_stuck(int who) { return who == OS_VIEW_PARTNER || who == OS_VIEW_SHELF; }

#define OS_VIEW_SF207_MS 3000u
#define OS_VIEW_SETTLE_MS 1500u
#define OS_VIEW_WINDOW_MS 60000u
#define OS_VIEW_LOG_MS 10000u
#define OS_VIEW_TRIES 3
typedef struct { int armed, tries; uint32_t t207, t_end, since; } os_view_back_t;
typedef struct { unsigned area; int coop, sf206, sf207, act, who, busy; } os_view_back_in;   /* busy: a scene, a grab, or another camera with a right to the view */
/* 1 = give the views back now: the shelf scene happened, is over, and viewport 0 has stayed on the puppet or a shelf camera */
static int os_view_back_step(os_view_back_t *v, const os_view_back_in *in, uint32_t now)
{
#ifdef OS_MODEL_BEFORE_VIEW_BACK
    (void)v, (void)in, (void)now;
    return 0;
#else
    if (in->area != OS_SHELF_A || !in->coop || !in->sf206) {
        memset(v, 0, sizeof *v);
        return 0;
    }
    if (in->act == 6) v->armed = 1;
    if (!v->armed) return 0;
    if (!in->sf207) v->t207 = 0;
    else if (!v->t207) v->t207 = now ? now : 1;
    int over = (in->act != 6 && in->act != 7) || (v->t207 && now - v->t207 >= OS_VIEW_SF207_MS);
    if (!over) v->t_end = 0;
    else if (!v->t_end) v->t_end = now ? now : 1;
    if (!over || now - v->t_end > OS_VIEW_WINDOW_MS || in->busy || !os_view_stuck(in->who)) return v->since = 0;
    if (!v->since) v->since = now ? now : 1;
    if (now - v->since < OS_VIEW_SETTLE_MS || v->tries >= OS_VIEW_TRIES) return 0;
    v->tries++, v->since = 0;
    return 1;
#endif
}

/* The rule above waits while anything with a right to the view may be going on (busy), gives up a minute after the scene, and knows only the shelf. Playtest 2026-12-29: Moira's PC showed
 * the shelf, then Claire, for seven minutes, until the next cutscene. A human who walks about under its own control is in no scene, grab or demo on its PC: the view belongs to it,
 * whatever the rest says. Only the time spent walking counts (OS_VIEW_FREE_MS in all). A camera that is neither player's nor the shelf's (OTHER) counts right after the shelf scene only. */
#define OS_VIEW_FREE_MS 1500u
#define OS_VIEW_FREE_OTHER_MS 30000u
typedef struct { uint32_t walked, last, tries; } os_view_free_t;
static int os_view_free_step(os_view_free_t *v, int coop, int who, int walking, int after_shelf, uint32_t now)
{
#ifdef OS_MODEL_BEFORE_VIEW_FREE
    (void)v, (void)coop, (void)who, (void)walking, (void)after_shelf, (void)now;
    return 0;
#else
    uint32_t dt = v->last ? now - v->last : 0;
    v->last = now ? now : 1;
    if (!coop || !(os_view_stuck(who) || (who == OS_VIEW_OTHER && after_shelf))) return v->walked = v->tries = 0;
    if (!walking) return 0;
    v->walked += dt > 100u ? 100u : dt;
    if (v->walked < OS_VIEW_FREE_MS) return 0;
    v->walked = 0;
    return (int)++v->tries;   /* 1 = the gentle way first, 2 and more = by force */
#endif
}

/* The zombie of the shelf scene is taken away by Claire's own actions (gone on her PC in the frame of 6 -> 7). Where she is a puppet it stayed: alive under the shelf, and as the host's
 * record it was asked for again on her PC every second for five minutes. Once the scene is over there: 1 = end it now */
static int os_shelf_zombie_left(int scene, int me_moira, int claire_puppet, int hp)
{
#ifdef OS_MODEL_BEFORE_VIEW_FREE
    (void)scene, (void)me_moira, (void)claire_puppet, (void)hp;
    return 0;
#else
    return scene == 2 && me_moira && claire_puppet && hp > 0;
#endif
}

/* The same zombie while the scene runs. Claire's trial actions order it about: 228 she is seized (cEm1100ActTrial01), 229 the finish (cEm1100ActTrial02, it goes limp), and it is taken away
 * when the finish motion 0F20 gives way to 0F0E (0x6DCC42). A puppet only plays the motions of those actions, so on Moira's PC it fought on, untouched, for 25 s after its death on Claire's
 * (playtest 2026-12-29 20:51:27 .. 20:51:53). Each order is repeated once, from the owner's action and body motion; Claire lifting the shelf (peer_end) means it is gone in any case. */
enum { OS_SZ_NONE, OS_SZ_SEIZE, OS_SZ_FINISH, OS_SZ_REMOVE };
#define OS_SZ_ACT_SEIZE 228u
#define OS_SZ_ACT_FINISH 229u
#define OS_SZ_MOT_FINISH 0x0F20u
#define OS_SZ_MOT_AFTER 0x0F0Eu
typedef struct { unsigned given; int falling, gone; } os_shelf_zombie_t;
typedef struct { int scene, me_moira, claire_puppet, zombie, peer_end; unsigned owner_act, owner_mot; } os_shelf_zombie_in;   /* scene: SF[206] is on in the shelf's area */
static int os_shelf_zombie_step(os_shelf_zombie_t *z, const os_shelf_zombie_in *in)
{
#ifdef OS_MODEL_BEFORE_ZOMBIE_STEP
    (void)z, (void)in;
    return OS_SZ_NONE;
#else
    if (!in->scene) return memset(z, 0, sizeof *z), OS_SZ_NONE;
    if (!in->me_moira || !in->claire_puppet || !in->zombie || z->gone) return OS_SZ_NONE;
    if (z->given == OS_SZ_ACT_FINISH && in->owner_mot == OS_SZ_MOT_FINISH) z->falling = 1;
    if (in->peer_end || (z->falling && in->owner_mot == OS_SZ_MOT_AFTER)) return z->gone = 1, OS_SZ_REMOVE;
    if (z->given == OS_SZ_ACT_FINISH || in->owner_act == z->given) return OS_SZ_NONE;
    z->given = in->owner_act == OS_SZ_ACT_SEIZE || in->owner_act == OS_SZ_ACT_FINISH ? in->owner_act : 0;
    return z->given == OS_SZ_ACT_FINISH ? OS_SZ_FINISH : z->given ? OS_SZ_SEIZE : OS_SZ_NONE;
#endif
}

/* The view is on the other character while this PC's human has its own back. The rules above wait for a walk or for the end of the "follow the partner" lock and of any set model that looks
 * like a demo; in the playtest of 2026-12-29 20:51 Moira stood free and aimed, and neither came for a minute. Being in control is enough: only a scene that really runs keeps the view
 * (sc_playing / sDemo), and after the shelf not even that for long. Any area, any role. */
#define OS_VIEW_OWN_MS 400u
#define OS_VIEW_OWN_SCENE_MS 1500u
#define OS_VIEW_OWN_TRIES 5
#define OS_VIEW_OWN_SLOW_MS 5000u
typedef struct { uint32_t since; int tries; } os_view_own_t;
typedef struct { int coop, who, control, scene, after_shelf; } os_view_own_in;
static int os_view_own_step(os_view_own_t *v, const os_view_own_in *in, uint32_t now)
{
#ifdef OS_MODEL_BEFORE_VIEW_OWN
    (void)v, (void)in, (void)now;
    return 0;
#else
    if (!in->coop || !os_view_stuck(in->who)) return memset(v, 0, sizeof *v), 0;
    if (!in->control || (in->scene && !in->after_shelf)) return v->since = 0;
    if (!v->since) v->since = now ? now : 1;
    uint32_t need = v->tries >= OS_VIEW_OWN_TRIES ? OS_VIEW_OWN_SLOW_MS : in->scene ? OS_VIEW_OWN_SCENE_MS : OS_VIEW_OWN_MS;
    if (now - v->since < need) return 0;
    v->since = now ? now : 1;
    return ++v->tries;   /* 2 and more: by force */
#endif
}

/* Viewport 1. This PC shows one full-screen view (mode 0), viewport 0. The start of an in-engine scene (0xA9D260) switches viewport 1 on where the two players follow different viewports
 * (0xCF0 / 0xCF4 = 0 / 1: Claire's PC, never Moira's 1 / 1), and its end (0xA9EFD0) puts the partner's camera there; only a refresh of the views takes both away. Playtest 2026-12-29 22:23:56:
 * viewport 0 was right, Claire's PC showed Moira for two minutes. Outside a scene nothing in mode 0 has a right to viewport 1; a grab, the shelf or the "follow the partner" lock empty it themselves
 * and borrow viewport 0, which this rule never touches. */
#define OS_VIEW_SECOND_MS 250u
typedef struct { uint32_t since; } os_view_second_t;
typedef struct { int coop, mode, scene, cam, shown; } os_view_second_in;   /* cam / shown: viewport 1 holds a camera / is switched on */
static int os_view_second_step(os_view_second_t *v, const os_view_second_in *in, uint32_t now)
{
#ifdef OS_MODEL_BEFORE_VIEW_SECOND
    (void)v, (void)in, (void)now;
    return 0;
#else
    if (!in->coop || in->mode != 0 || in->scene || !(in->cam || in->shown)) return v->since = 0;
    if (!v->since) {
        v->since = now ? now : 1;
        return 0;
    }
    if (now - v->since < OS_VIEW_SECOND_MS) return 0;
    v->since = 0;
    return 1;
#endif
}

/* May this action be the human's own? (INT_MIN and "held" are the caller's: glue_is_held.) 128 = carried, 226..230 = the shelf's trial actions, whose camera is the scene's */
static int os_view_act_free(unsigned act) { return act != 0x80000000u && act != 128u && !(act >= 226u && act <= 230u); }

/* what h_intel_update does with a client's replica */
enum { OS_AI_MHIT = 1, OS_AI_RUN = 2, OS_AI_SKIP = 4 };
static int os_replica_ai_plan(int shelf_scripted)
{
#ifdef OS_MODEL_BEFORE_SHELF_MHIT
    if (shelf_scripted) return OS_AI_RUN;
#endif
    return OS_AI_MHIT | (shelf_scripted ? OS_AI_RUN : OS_AI_SKIP);
}

/* the shelf scene still counts for a moment past SF[207]: the stock releases Moira right after it, the escape must not get there first */
typedef struct { uint32_t t_end; int ended; } os_shelf_scene_t;   /* ended: 0 no, 1 in the grace time, 2 over */
/* for os_prop_shelf_locked / os_shelf_zombie_left */
static int os_shelf_phase(const os_shelf_scene_t *s, int in_scene) { return s->ended == 2 ? 2 : in_scene && !s->ended; }
static int os_shelf_scene_step(os_shelf_scene_t *s, unsigned area, int sf206, int sf207, uint32_t now)
{
    if (area != OS_SHELF_A || !sf206) return s->ended = 0;
    if (!sf207) {
        s->ended = 0;
        return 1;
    }
#ifdef OS_MODEL_BEFORE_SHELF_GRACE
    (void)now;
    return 0;
#else
    if (!s->ended) s->ended = 1, s->t_end = now;
    if (s->ended == 1 && now - s->t_end < OS_SHELF_END_GRACE_MS) return 1;
    s->ended = 2;   /* latched: the tick wrapping round does not open the grace time again */
    return 0;
#endif
}

static unsigned os_no_holder_escape_ms(int shelf_scene)
{
#ifdef OS_MODEL_BEFORE_SHELF_HOLD
    (void)shelf_scene;
    return OS_NO_HOLDER_ESCAPE_MS;
#else
    return shelf_scene ? OS_SHELF_SCENE_ESCAPE_MS : OS_NO_HOLDER_ESCAPE_MS;
#endif
}

/* Bounded safety escape for set-model traps (such as uSm1871 sDemo slot 4 holding Moira)
 * where act == INT_MIN && (flags7900 & 0x2000), no enemy holder was ever found, and no
 * uSmPlayerDemo cutscene is running. Normal enemy grabs keep glue_hold_step semantics. */
static int os_hold_no_holder_escape(int held, int holder_found, int holder_seen, int player_demo_running,
                                    unsigned held_ms, int retry_ok, int shelf_scene)
{
#if defined(OS_MODEL_RELEASE020) || defined(OS_MODEL_BEFORE_SHELF)
    (void)held, (void)holder_found, (void)holder_seen, (void)player_demo_running, (void)held_ms, (void)retry_ok, (void)shelf_scene;
    return 0;
#else
    if (!held || holder_found || holder_seen || player_demo_running || !retry_ok) return 0;
    return held_ms >= os_no_holder_escape_ms(shelf_scene);
#endif
}

/* A carried object (uSmInteractive, action 1 = Pickup / held) is attached to its holder: its +0x40 / +0x50 then hold the position / rotation RELATIVE to the holder
 * (pair runs wpB2c 17:42 (154,1,4) and wpB3c 22:40:14 (151,1,0): (-81.2,-74.4,10.5) on the carrier's PC). Sent as they are, the partner's PC wrote them as a world position: its
 * copy of the box left the room (to near the world origin) for the whole carry and came back only with the put-down. The sample to send for one scan:
 *   - not carried / not held: the raw +0x40 / +0x50;
 *   - held, the raw position lies at the holder (within OS_CARRY_NEAR: before it is attached, at the put-down): the raw transform;
 *   - held, attached: the root matrix translation (+0xE0) when THAT lies at the holder, with the last world rotation (the relative one would turn the partner's copy);
 *   - otherwise (no holder known, neither position at the holder): no sample (returns 0; the caller keeps its base, the partner's copy stays where it was until the rest).
 * holder = the world position of the action's actor (+0x40 of the player), NULL when unknown. -DOS_MODEL_BEFORE_WPB3C = the logic before this rule (raw always). */
#define OS_CARRY_NEAR 400.0f
static int os_near(const float a[3], const float b[3], float r)
{
    float dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return dx * dx + dy * dy + dz * dz <= r * r;
}
/* Attached = the box hangs on its holder: +0x40 is then relative (wpB3d: (-81.2,-74.4,10.5)) while the root matrix translation +0xE0 is the world position; a free object has
 * +0x40 == +0xE0 (the world matrix of an object without a parent is its own transform; os_write_xf writes both). */
#define OS_ATTACH_EPS 50.0f
static int os_carry_attached(const os_xf_t *raw, const float mat_t[3])
{
    return mat_t && !os_near(raw->p, mat_t, OS_ATTACH_EPS);
}

/* Who acts on a carried box NOW. The game keeps the box in action 1 with the carrier as the action's actor after the put-down (pair run wpB3d: 23:13:18 (151,1,0) on the
 * checker and 23:20:15 (154,1,4) 20 s after the put-down, both "act 1 actor LOCAL" with +0x40 = the world position). Taken as it is, the carrier's PC stayed the box's local
 * owner for good: it ignored every later sample of the partner (wpB3d 23:21:42: Natalia picked (154,1,4) up on her PC and carried it to x 27766, copy 2 sent 18 samples,
 * copy 1 applied none and kept the box at 27507.7) and never sent the final rest of its own put-down. So the actor of a carried box counts only while it is attached.
 * -DOS_MODEL_BEFORE_WPB3D = the rule before (the action's actor as it is). */
static int os_carry_actor(int kind, int act, int actor, const os_xf_t *raw, const float mat_t[3])
{
#ifdef OS_MODEL_BEFORE_WPB3D
    (void)kind, (void)act, (void)raw, (void)mat_t;
    return actor;
#else
    if (kind != OS_MOVE_CARRY || act != 1 || actor == OS_ACT_NONE || !mat_t) return actor;
    return os_carry_attached(raw, mat_t) ? actor : OS_ACT_NONE;
#endif
}

static int os_carry_sample(int kind, int act, const os_xf_t *raw, const float mat_t[3], const float *holder, const os_xf_t *base, os_xf_t *out)
{
    *out = *raw;
#ifdef OS_MODEL_BEFORE_WPB3C
    (void)kind, (void)act, (void)mat_t, (void)holder, (void)base;
    return 1;
#else
    if (kind != OS_MOVE_CARRY || act != 1) return 1;
#ifndef OS_MODEL_BEFORE_WPB3D
    if (mat_t && !os_carry_attached(raw, mat_t)) return 1;   /* free (before the attach, after the put-down): +0x40 is the world position */
#endif
    if (!holder) return 0;
    if (os_near(raw->p, holder, OS_CARRY_NEAR)) return 1;
    if (mat_t && os_near(mat_t, holder, OS_CARRY_NEAR)) {
        for (int i = 0; i < 3; i++) out->p[i] = mat_t[i];
        for (int i = 0; i < 4; i++) out->q[i] = base->q[i];
        return 1;
    }
    return 0;
#endif
}

/* event body: i32 a, u16 b, u16 c, u8 flags, u8 sender slot, u16 seq, f32 pos[3], f32 quat[4], i32 action id = 44 bytes */
#define OS_PROP_LEN 44
typedef struct { int a; unsigned b, c; int flags, slot; unsigned short seq; os_xf_t xf; int act; } os_prop_msg_t;

static int os_prop_pack(const os_prop_msg_t *m, unsigned char *b)
{
    memcpy(b, &m->a, 4);
    b[4] = (unsigned char)(m->b & 0xFF), b[5] = (unsigned char)(m->b >> 8), b[6] = (unsigned char)(m->c & 0xFF), b[7] = (unsigned char)(m->c >> 8);
    b[8] = (unsigned char)m->flags, b[9] = (unsigned char)m->slot;
    b[10] = (unsigned char)(m->seq & 0xFF), b[11] = (unsigned char)(m->seq >> 8);
    memcpy(b + 12, m->xf.p, 12), memcpy(b + 24, m->xf.q, 16), memcpy(b + 40, &m->act, 4);
    return OS_PROP_LEN;
}

static int os_prop_unpack(const unsigned char *b, int len, os_prop_msg_t *m)
{
    if (len < OS_PROP_LEN) return 0;
    memcpy(&m->a, b, 4);
    m->b = b[4] | (b[5] << 8), m->c = b[6] | (b[7] << 8);
    m->flags = b[8], m->slot = b[9];
    m->seq = (unsigned short)(b[10] | (b[11] << 8));
    memcpy(m->xf.p, b + 12, 12), memcpy(m->xf.q, b + 24, 16), memcpy(&m->act, b + 40, 4);
    for (int i = 0; i < 3; i++)
        if (!(m->xf.p[i] > -1.0e6f && m->xf.p[i] < 1.0e6f)) return 0;   /* also rejects NaN */
    for (int i = 0; i < 4; i++)
        if (!(m->xf.q[i] >= -1.01f && m->xf.q[i] <= 1.01f)) return 0;
    return 1;
}

/* ---------------------------------------------------------------- scenario flags as bit words */
#define OS_SF_WORDS 16                 /* 512 flags: an index below 0x200 is the current area (FUN_00975B50) */
#define OS_EP_AREA 99                  /* EpisodeFlag[n] = global scenario flag 99000 + n (getter 0x8681B0); marker in the SF event's area field */
#define OS_EP_BASE 99000
#ifdef OS_MODEL_RELEASE020
#define OS_SF_LIMIT 300                /* release-020: SF_N 300 (scen.inc) */
#else
#define OS_SF_LIMIT 512
#endif

/* bit of flag i in its word: 0x80000000 >> (i & 31) of word i >> 5 (FUN_00A90510) */
static int os_sf_bit(const unsigned *w, int i) { return (w[i >> 5] >> (31 - (i & 31))) & 1; }
static void os_sf_setbit(unsigned *w, int i) { w[i >> 5] |= 0x80000000u >> (i & 31); }

/* flags that rose between two scans, up to max, below OS_SF_LIMIT (episode = 1: the EpisodeFlag block, release-020 never scanned it) */
static int os_sf_rising(const unsigned *prev, const unsigned *cur, int episode, int *out, int max)
{
    int n = 0;
#ifdef OS_MODEL_RELEASE020
    if (episode) return 0;
#endif
    int lim = episode ? OS_SF_WORDS * 32 : OS_SF_LIMIT;
    for (int i = 0; i < lim && n < max; i++)
        if (os_sf_bit(cur, i) && !os_sf_bit(prev, i)) out[n++] = i;
    return n;
}

/* the receiver's range check of a single SF event (index of the current area, or of the EpisodeFlag block) */
static int os_sf_index_ok(int idx) { return idx >= 0 && idx < OS_SF_LIMIT; }

/* digest: i32 area (OS_EP_AREA for the EpisodeFlags), u8 kind (0 area, 1 episode), u8 word count, u32 words[] */
#define OS_DIGEST_LEN (6 + 4 * OS_SF_WORDS)
static int os_digest_pack(int area, int kind, const unsigned *w, unsigned char *b)
{
    memcpy(b, &area, 4);
    b[4] = (unsigned char)kind, b[5] = OS_SF_WORDS;
    memcpy(b + 6, w, 4 * OS_SF_WORDS);
    return OS_DIGEST_LEN;
}

static int os_digest_unpack(const unsigned char *b, int len, int *area, int *kind, unsigned *w)
{
    if (len < 6) return 0;
    int nw = b[5];
    if (nw < 1 || nw > OS_SF_WORDS || len < 6 + 4 * nw) return 0;
    memcpy(area, b, 4);
    *kind = b[4];
    if (*kind > 1) return 0;
    memset(w, 0, 4 * OS_SF_WORDS);
    memcpy(w, b + 6, 4 * (size_t)nw);
    return 1;
}

/* flags set in the digest and clear here (the receiver sets them: sets only, as the SF sync does) */
static int os_digest_missing(const unsigned *digest, const unsigned *local, int lim, int *out, int max)
{
    int n = 0;
    for (int i = 0; i < lim && i < OS_SF_WORDS * 32 && n < max; i++)
        if (os_sf_bit(digest, i) && !os_sf_bit(local, i)) out[n++] = i;
    return n;
}

/* the digest is due at the first scan after the quiet window (in_window: this scan took a new baseline) */
static int os_digest_due(int was_in_window, int in_window)
{
#ifdef OS_MODEL_RELEASE020
    (void)was_in_window, (void)in_window;
    return 0;
#else
    return was_in_window && !in_window;
#endif
}

/* one scan after the baseline: send the digest now? *pending = a baseline was taken and its digest is not out yet; can_send = the session is in its PLAYING phase (and the
 * switches are on). Pair run osPB 2026-11-07 (`work\runs\20261107-070911-osPB`): at the 153 -> 151 change both copies took the 151 baseline while the glue was "loading"
 * (copy 1 07:16:53.554 running -> loading, barrier open 07:17:16.237); the next scan found the digest due but could not send it, and the old code dropped it: no
 * "SF digest ... area 151" in either log, and copy 2's SF[5] / SF[80] (risen at 07:16:59.937, inside the load) were never sent. Now the digest waits for PLAYING. */
static int os_digest_step(int *pending, int can_send)
{
#if defined(OS_MODEL_RELEASE020)
    *pending = 0;
    (void)can_send;
    return 0;
#elif defined(OS_MODEL_BEFORE_OSPB)
    int due = os_digest_due(*pending, 0);
    *pending = 0;
    return due && can_send;
#else
    if (!*pending || !can_send) return 0;
    *pending = 0;
    return 1;
#endif
}

/* a digest (or SF event) for an area this PC is not in yet (the stage gate lets the two PCs change the area up to some seconds apart): kept this long */
#define OS_PEND_MS 15000u
typedef struct { int area, valid; unsigned t; unsigned w[OS_SF_WORDS]; } os_pend_t;

static void os_pend_store(os_pend_t *p, int area, const unsigned *w, unsigned now)
{
#ifdef OS_MODEL_RELEASE020
    (void)p, (void)area, (void)w, (void)now;
#else
    if (p->valid && p->area == area)
        for (int i = 0; i < OS_SF_WORDS; i++) p->w[i] |= w[i];   /* two digests of the same area: union (sets only) */
    else
        memcpy(p->w, w, sizeof p->w);
    p->area = area, p->valid = 1, p->t = now;
#endif
}

/* returns 1 and the words when this PC is now in the pending digest's area; drops it after OS_PEND_MS */
static int os_pend_take(os_pend_t *p, int area, unsigned now, unsigned *w)
{
    if (!p->valid) return 0;
    if (now - p->t > OS_PEND_MS) {
        p->valid = 0;
        return 0;
    }
    if (p->area != area) return 0;
    memcpy(w, p->w, sizeof p->w);
    p->valid = 0;
    return 1;
}

#endif
