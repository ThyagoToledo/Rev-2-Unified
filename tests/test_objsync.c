/* test_objsync.c: offline model of the object sync (native/objsync_logic.h, stage 10: gaps G1-G4 of the Episode 1 maps).
 * Every check describes a case of the two Episode 1 halves (notes\objsync.md 5); built with -DOS_MODEL_RELEASE020 (the behaviour of release-020) the suite must fail: tests/build.sh checks both. */
#include <stdio.h>
#include <string.h>
#include "../native/objsync_logic.h"

static int g_fail, g_checks;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* class chains as classes_name prints them (live format: "vtable exe+.., DTI ..: name(size) : parent(size) : ...") */
static const char *CH_SHUTTER = "vtable exe+eef5a0, DTI 0156b5b8: uSm0418(43d0) : uSmShutterCoop(43d0) : uSmCoopBase(43c0) : uSetModel(4350) : uBioModel(19f0) : uModel(1960)";
static const char *CH_PAIR = "vtable exe+eef2e0, DTI 0156b3fc: uSmPairCoop(43e0) : uSmCoopBase(43c0) : uSetModel(4350) : uBioModel(19f0)";
static const char *CH_DOOR = "vtable exe+ee97c8, DTI 0156ae80: uSm0402(43d0) : uSmDoorCoop(43d0) : uSmCoopBase(43c0) : uSetModel(4350)";
static const char *CH_DEMO = "vtable exe+edf428, DTI 0156a000: uSmCoopDemo(4400) : uSetModel(4350)";
static const char *CH_PRESS = "vtable exe+f62458, DTI 01574c2c: uSm1805(4450) : uSmPress(4450) : uSmMoveBox(43d0) : uSetModel(4350)";
static const char *CH_HOLD = "vtable exe+f60338, DTI 01574770: uSm1160(46d0) : uSmInteractive(46d0) : uSmMoveBox(43d0) : uSetModel(4350)";
static const char *CH_BRICK = "vtable exe+f60bf8, DTI 01574790: uSm1814(46d0) : uSmInteractive(46d0) : uSmMoveBox(43d0) : uSetModel(4350)";
static const char *CH_BRICK_INF = "vtable exe+f5fac0, DTI 0157472c: uSm1928(46f0) : uSmInteractiveResetPos(46f0) : uSmInteractive(46d0) : uSmMoveBox(43d0) : uSetModel(4350)";
static const char *CH_CHECKER = "vtable exe+f61388, DTI 01574884: uSm1769(4480) : uSmMoveBoxPosChecker(4480) : uSetModel(4350)";
static const char *CH_CELL = "vtable exe+f81230, DTI 0157c000: uSm0453(4380) : uSmSlideDoor(4380) : uSmDoor(4370) : uSetModel(4350)";

static void t_kinds(void)
{
    CHECK(os_kind_of(CH_SHUTTER) == OS_COOP_SHUTTER);
    CHECK(os_kind_of(CH_PAIR) == OS_COOP_PAIR);
    CHECK(os_kind_of(CH_DOOR) == OS_COOP_DOOR);
    CHECK(os_kind_of(CH_DEMO) == OS_COOP_OTHER);
    CHECK(os_kind_of(CH_PRESS) == OS_MOVE_PRESS);          /* 101 (101,3,3/4), 151 (151,3,3/4) push boxes */
    CHECK(os_kind_of(CH_HOLD) == OS_MOVE_CARRY);           /* (151,1,0) room 4, (154,1,4) the box that frees Natalia's hole */
    CHECK(os_kind_of(CH_BRICK) == OS_MOVE_CARRY);
    CHECK(os_kind_of(CH_BRICK_INF) == OS_MOVE_CARRY);
    CHECK(os_kind_of(CH_CHECKER) == OS_PLAIN);             /* uSmMoveBoxPosChecker is no box: the name starts like uSmMoveBox but is another class */
    CHECK(os_kind_of(CH_CELL) == OS_PLAIN);
    CHECK(os_kind_of(NULL) == OS_PLAIN);
    /* stage 454: the finale helicopters are never mirrored (live allepP20: the DOOR replay of their actions ended the game) */
    {
        const char *heli = "vtable exe+f5a1c0, DTI 015736e4: uSm1926(43a0) : uSmLastHelicopter(43a0) : uSetModel(4350)";
        const char *soft = "vtable exe+f5a2c0, DTI 01577468: uSm8795(4a80) : uSmSoftEventHeliOne(4a80) : uSmSoftEvent(4a00) : uSetModel(4350)";
        CHECK(os_kind_of(heli) == OS_SCRIPTED);
        CHECK(os_kind_of(soft) == OS_SCRIPTED);
        CHECK(!os_door_send(OS_SCRIPTED, 1, OS_ACT_NONE, 2));
        CHECK(!os_door_apply(OS_SCRIPTED, 1, OS_ACT_NONE));
        CHECK(os_door_send(OS_PLAIN, 1, OS_ACT_NONE, 2));
    }
    CHECK(!os_has_class("x: uSmMoveBoxPosChecker(1)", "uSmMoveBox"));
    CHECK(os_has_class("x: a(1) : uSmMoveBox(2)", "uSmMoveBox"));
}

/* DOOR action mirror: what the scan sends, what the receiver replays with ChangeAction */
static void t_door_policy(void)
{
    /* plain set models: unchanged */
    CHECK(os_door_send(OS_PLAIN, 3, OS_ACT_NONE, 2));
    CHECK(os_door_apply(OS_PLAIN, 3, OS_ACT_NONE));
    /* a push: uSm1805 0 -> 1..4 (Press, direction). The receiver's ChangeAction has no actor and the Press start calls the actor's +0x36C: never replayed, never sent */
    for (int a = 1; a <= 4; a++) {
        CHECK(!os_door_send(OS_MOVE_PRESS, a, OS_ACT_LOCAL, 2));
        CHECK(!os_door_apply(OS_MOVE_PRESS, a, OS_ACT_NONE));
    }
    CHECK(!os_door_apply(OS_MOVE_PRESS, 0, OS_ACT_NONE));
    /* carried objects: Pickup (1) has a carrier on the sender only: not mirrored; Break / Broken (2..5) are: the brick is gone on both PCs */
    CHECK(!os_door_send(OS_MOVE_CARRY, 1, OS_ACT_LOCAL, 2));
    CHECK(!os_door_apply(OS_MOVE_CARRY, 1, OS_ACT_NONE));
    CHECK(!os_door_apply(OS_MOVE_CARRY, 0, OS_ACT_NONE));
    CHECK(os_door_send(OS_MOVE_CARRY, 2, OS_ACT_LOCAL, 2));
    CHECK(os_door_send(OS_MOVE_CARRY, 4, OS_ACT_NONE, 2));
    CHECK(os_door_apply(OS_MOVE_CARRY, 4, OS_ACT_NONE));
    CHECK(!os_door_apply(OS_MOVE_CARRY, 2, OS_ACT_LOCAL));   /* this PC's human carries its copy: not taken from his hands */
    CHECK(!os_door_send(OS_MOVE_CARRY, 2, OS_ACT_REMOTE, 2));
    CHECK(!os_door_send(OS_MOVE_OTHER, 1, OS_ACT_LOCAL, 2));
    /* co-op: the replay of the partner's press makes this PC's copy change too (actor = the partner's puppet): no echo */
    CHECK(os_door_send(OS_COOP_SHUTTER, 1, OS_ACT_LOCAL, 2));
    CHECK(os_door_send(OS_COOP_SHUTTER, 1, OS_ACT_NONE, 2));
    CHECK(!os_door_send(OS_COOP_SHUTTER, 1, OS_ACT_REMOTE, 2));
    CHECK(!os_door_send(OS_COOP_DOOR, 1, OS_ACT_REMOTE, 2));
    CHECK(!os_door_send(OS_COOP_DOOR, 1, OS_ACT_LOCAL, 0));
}

/* the echo of a replay whose action instance kept no actor: pair run osPB 2026-11-07 07:22:56, copy 1, (151,160,102): replay at 56.162, its scan saw 0 -> 1 at 56.234 with the
 * actor not the puppet (no new action instance) and sent it back; only the partner's busy guard stopped a phantom press of "slot 0" there */
static void t_replay_echo(void)
{
    unsigned rp = 0x00A1B2C3u;
    CHECK(os_replay_echo(OS_COOP_SHUTTER, 1, OS_ACT_NONE, rp, rp + 72));     /* the run */
    CHECK(os_replay_echo(OS_COOP_SHUTTER, 1, OS_ACT_REMOTE, rp, rp + 72));   /* the normal case is caught by os_door_send too */
    CHECK(os_replay_echo(OS_COOP_PAIR, 1, OS_ACT_NONE, rp, rp + 1999));
    CHECK(os_replay_echo(OS_COOP_DOOR, 1, OS_ACT_NONE, 0xFFFFFF00u, 0x00000100u));   /* across the 2^32 wrap of GetTickCount */
    CHECK(!os_replay_echo(OS_COOP_SHUTTER, 1, OS_ACT_LOCAL, rp, rp + 72));  /* this PC's human pressed: a real press, sent */
    CHECK(!os_replay_echo(OS_COOP_SHUTTER, 1, OS_ACT_NONE, rp, rp + 2000)); /* window over */
    CHECK(!os_replay_echo(OS_COOP_SHUTTER, 1, OS_ACT_NONE, 0, 72));         /* never replayed */
    CHECK(!os_replay_echo(OS_COOP_SHUTTER, 3, OS_ACT_NONE, rp, rp + 72));   /* Opening (2 -> 3, actor = the set model): not a press, the receiver skips it anyway */
    CHECK(!os_replay_echo(OS_PLAIN, 1, OS_ACT_NONE, rp, rp + 72));
    CHECK(!os_replay_echo(OS_MOVE_PRESS, 1, OS_ACT_NONE, rp, rp + 72));
    /* the whole decision of the scan for the run's transition: the old rule alone sent it */
    int send = !os_replay_echo(OS_COOP_SHUTTER, 1, OS_ACT_NONE, rp, rp + 72) && os_door_send(OS_COOP_SHUTTER, 1, OS_ACT_NONE, 2);
    CHECK(!send);
}

/* G1: press replay of the co-op classes */
static void t_coop_plan(void)
{
    CHECK(os_coop_plan(OS_COOP_DOOR, 1, 0, 1, 2) == OS_RP_ACT);         /* proven in 6f, unchanged */
    CHECK(os_coop_plan(OS_COOP_SHUTTER, 1, 0, 1, 2) == OS_RP_FULL);     /* the stock press: +0x4230[slot], vf +0x1F4 (the shutter's opening side), then Act */
    CHECK(os_coop_plan(OS_COOP_PAIR, 1, 0, 1, 2) == OS_RP_FULL);
    CHECK(os_coop_plan(OS_COOP_OTHER, 1, 0, 1, 2) == OS_RP_ACT);
    CHECK(os_coop_plan(OS_COOP_DOOR, 1, 0, 1, 3) == OS_RP_FULL);
    CHECK(os_coop_plan(OS_COOP_SHUTTER, 3, 0, 1, 2) == OS_RP_SKIP_NOTPRESS);   /* Opening is the chain's own business */
    CHECK(os_coop_plan(OS_COOP_SHUTTER, 0, 1, 1, 2) == OS_RP_SKIP_NOTPRESS);
    CHECK(os_coop_plan(OS_COOP_SHUTTER, 1, 1, 1, 2) == OS_RP_SKIP_BUSY);
    CHECK(os_coop_plan(OS_COOP_PAIR, 1, 2, 1, 2) == OS_RP_SKIP_BUSY);
    CHECK(os_coop_plan(OS_COOP_PAIR, 1, 0, 0, 2) == OS_RP_SKIP_NOPRESSER);
    /* SmCoopAccess(1) on this PC only: the presser's PC accepted, so the copy's mAccessType is held at 0 for the replay */
    CHECK(os_access_override(1, 1));
    CHECK(!os_access_override(0, 1));
    CHECK(!os_access_override(1, 0));
    CHECK(!os_access_restore_due(1000, 1500, 0));
    CHECK(os_access_restore_due(1000, 1500, 1));
    CHECK(os_access_restore_due(1000, 1000 + OS_ACCESS_HOLD_MS, 0));
    /* border shutter with two layout ids: alias by kind and distance */
    CHECK(os_alias_ok(OS_COOP_SHUTTER, OS_COOP_SHUTTER, 0, -23, 0));     /* (100,161,160) y 1600 = (101,160,105) y 1577 */
    CHECK(!os_alias_ok(OS_COOP_SHUTTER, OS_COOP_DOOR, 0, 0, 0));
    CHECK(!os_alias_ok(OS_COOP_SHUTTER, OS_COOP_SHUTTER, 200, 0, 0));
    CHECK(!os_alias_ok(OS_PLAIN, OS_PLAIN, 0, 0, 0));
}

/* ---- G2: two PCs with the same box; a frame loop at 10 Hz ---- */
typedef struct {
    os_prop_t e;
    os_xf_t box;          /* this PC's copy of the box */
    int actor;            /* who acts on this PC's copy */
    int sent, applied, sent_final;
} pc_t;

typedef struct { os_prop_msg_t m[64]; int n; } wire_t;

static void pc_init(pc_t *p, float x, float y, float z)
{
    memset(p, 0, sizeof *p);
    p->box.p[0] = x, p->box.p[1] = y, p->box.p[2] = z, p->box.q[3] = 1.0f;
    os_prop_learn(&p->e, &p->box);
}

static void pc_tick(pc_t *p, unsigned now, wire_t *out, int slot)
{
    int f = os_prop_tick(&p->e, &p->box, p->actor, now);
    if (!f) return;
    p->sent++;
    if (f & OS_PF_FINAL) p->sent_final++;
    if (out->n < 64) {
        os_prop_msg_t *m = &out->m[out->n++];
        memset(m, 0, sizeof *m);
        m->a = 101, m->b = 3, m->c = 3, m->flags = f, m->slot = slot, m->seq = p->e.seq_tx, m->xf = p->e.base, m->act = 0;
    }
}

static void pc_recv(pc_t *p, wire_t *in, unsigned now)
{
    for (int i = 0; i < in->n; i++) {
        unsigned char b[OS_PROP_LEN];
        os_prop_msg_t m;
        int len = os_prop_pack(&in->m[i], b);
        if (!os_prop_unpack(b, len, &m)) continue;
        int local = p->actor == OS_ACT_LOCAL ? OS_ACT_LOCAL : OS_ACT_NONE;
        if (os_prop_accept(&p->e, m.seq, local, now)) {
            p->box = m.xf;
            os_prop_applied(&p->e, &m.xf);
            p->applied++;
        }
    }
    in->n = 0;
}

static float dist3(const os_xf_t *a, const os_xf_t *b)
{
    float dx = a->p[0] - b->p[0], dy = a->p[1] - b->p[1], dz = a->p[2] - b->p[2];
    return dx * dx + dy * dy + dz * dz;
}

static void t_prop_push(void)
{
    pc_t a, b;
    wire_t ab = {0}, ba = {0};
    pc_init(&a, 5410, 2000, -18258), pc_init(&b, 5410, 2000, -18258);
    unsigned now = 10000;
    /* A's human pushes the box 155 units toward the checker (101,3,2) at (5255,2000,-18260) in 1.5 s */
    a.actor = OS_ACT_LOCAL;
    for (int k = 0; k < 15; k++, now += 100) {
        a.box.p[0] -= 10.3f;
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    CHECK(a.sent >= 12);
    CHECK(b.applied == a.sent);
    CHECK(b.sent == 0);                                   /* no echo from the receiver */
    /* the push ends; the end of the push snaps the box down 2 units (FUN_007DFD20 ground ray) */
    a.actor = OS_ACT_NONE;
    a.box.p[1] -= 2.0f;
    for (int k = 0; k < 30; k++, now += 100) {
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    CHECK(a.sent_final == 1);
    CHECK(dist3(&a.box, &b.box) < 0.01f);                  /* the partner's PC has the box at the checker too: its own checker sets EpisodeFlag[2] */
    CHECK(b.sent == 0);
    CHECK(b.e.owner == OS_OWN_REMOTE);                    /* the remote PC owns it for OS_REMOTE_MS after its last sample */
    for (int k = 0; k < 25; k++, now += 100) pc_tick(&b, now, &ba, 1);
    CHECK(b.e.owner == OS_OWN_NONE && b.sent == 0);
    /* now B's human carries it back a little: B owns it, A follows */
    b.actor = OS_ACT_LOCAL;
    for (int k = 0; k < 5; k++, now += 100) {
        b.box.p[2] += 20.0f;
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    b.actor = OS_ACT_NONE;
    for (int k = 0; k < 30; k++, now += 100) {
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    CHECK(b.sent >= 5);
    CHECK(dist3(&a.box, &b.box) < 0.01f);
}

/* pair run wpB3c 22:40:14 (151,1,0): while Barry holds the box its +0x40 reads (-81.2,-74.4,10.5) (relative to him); the partner's PC wrote that as a world position:
 * its box left the room for the whole carry. With os_carry_sample the partner's copy stays at the holder (or where it was) and ends on the checker. */
static int near_h(const os_xf_t *x, const float h[3]) { float dx = x->p[0] - h[0], dy = x->p[1] - h[1], dz = x->p[2] - h[2]; return dx * dx + dy * dy + dz * dz <= 400.0f * 400.0f; }
static void carry_scan(pc_t *a, int act, const os_xf_t *raw, const float *mt, const float *h, unsigned now, wire_t *ab)
{
    os_xf_t cur;
    if (!os_carry_sample(OS_MOVE_CARRY, act, raw, mt, h, &a->e.base, &cur)) cur = a->e.base;
    a->box = cur;
    pc_tick(a, now, ab, 0);
}
static void t_prop_carry(void)
{
    pc_t a, b;
    wire_t ab = {0}, ba = {0};
    pc_init(&a, 3854.4f, 2050.0f, -11798.4f), pc_init(&b, 3854.4f, 2050.0f, -11798.4f);
    a.box.q[1] = 0.110f, a.box.q[3] = 0.994f, os_prop_learn(&a.e, &a.box), b.box = a.box, os_prop_learn(&b.e, &b.box);
    unsigned now = 50000;
    float h[3] = {3874.1f, 2053.5f, -11742.9f}, mt[3];
    os_xf_t raw = a.box, rel = {{-81.2f, -74.4f, 10.5f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    a.actor = OS_ACT_LOCAL;
    carry_scan(&a, 1, &raw, raw.p, h, now, &ab), pc_recv(&b, &ab, now), now += 100;   /* the pick-up starts: still the world position */
    int far = 0, rot_ok = 1;
    for (int k = 1; k <= 12; k++, now += 100) {   /* attached: Barry walks to the checker (3990.3,2007.5,-12673.9) */
        h[0] = 3874.1f + (3980.2f - 3874.1f) * k / 12, h[1] = 2053.5f + (2009.5f - 2053.5f) * k / 12, h[2] = -11742.9f + (-12589.2f + 11742.9f) * k / 12;
        mt[0] = h[0] + 9.0f, mt[1] = h[1] + 40.0f, mt[2] = h[2] - 90.0f;
        carry_scan(&a, 1, &rel, mt, h, now, &ab);
        for (int i = 0; i < ab.n; i++) if (!near_h(&ab.m[i].xf, h)) far++;
        for (int i = 0; i < ab.n; i++) if (ab.m[i].xf.q[1] != 0.110f) rot_ok = 0;
        pc_recv(&b, &ab, now), pc_tick(&b, now, &ba, 1);
        if (!near_h(&b.box, h)) far++;
    }
    CHECK(far == 0);                     /* no sample and no state of the partner's copy away from the holder */
    CHECK(rot_ok);                       /* the world rotation of before the pick-up, not the relative one */
    CHECK(b.applied >= 10);
    os_xf_t put = {{3990.1f, 2009.4f, -12675.4f}, {0.0f, 0.110f, 0.0f, 0.994f}};
    carry_scan(&a, 1, &put, put.p, h, now, &ab), pc_recv(&b, &ab, now), now += 100;   /* put down: world again, action still 1 */
    a.actor = OS_ACT_NONE;
    for (int k = 0; k < 30; k++, now += 100) { carry_scan(&a, 0, &put, put.p, NULL, now, &ab); pc_recv(&b, &ab, now); pc_tick(&b, now, &ba, 1); }
    CHECK(a.sent_final == 1);
    CHECK(dist3(&b.box, &put) < 0.01f);  /* on the checker on the partner's PC too */
    CHECK(b.sent == 0);
    /* held with no holder known and a relative +0x40: no sample at all */
    os_xf_t o;
    CHECK(!os_carry_sample(OS_MOVE_CARRY, 1, &rel, NULL, NULL, &a.e.base, &o));
    float far_h[3] = {5000, 2000, -12000}, mt2[3] = {0, 0, 0};   /* neither the relative +0x40 nor the matrix lies at the holder: no sample */
    CHECK(!os_carry_sample(OS_MOVE_CARRY, 1, &rel, mt2, far_h, &a.e.base, &o));
    /* a push box and a carried object at rest pass through */
    CHECK(os_carry_sample(OS_MOVE_PRESS, 1, &rel, NULL, NULL, &a.e.base, &o) && o.p[0] == rel.p[0]);
    CHECK(os_carry_sample(OS_MOVE_CARRY, 0, &rel, NULL, NULL, &a.e.base, &o) && o.p[0] == rel.p[0]);
}

/* pair run wpB3d: after the put-down the box stays in action 1 with the carrier as its actor (23:13:18, 23:20:15). Barry carries (154,1,4) off the hole and puts it down
 * on his PC; later Natalia picks it up on HER PC (23:21:42) and carries it to x 27766. Without os_carry_actor Barry's PC stays the box's local owner: no final rest of his
 * put-down and none of Natalia's samples applied (copy 1 kept the box at 27507.7). Each PC's copy: free (+0x40 = +0xE0 = world) or attached (+0x40 relative, +0xE0 world). */
static void cpc_raw(const pc_t *p, int attached, const os_xf_t *rel, const float mt[3], os_xf_t *raw, float m[3])
{
    *raw = attached ? *rel : p->box;
    for (int i = 0; i < 3; i++) m[i] = attached ? mt[i] : p->box.p[i];
}
static void cpc_tick(pc_t *p, int attached, const os_xf_t *rel, const float mt[3], const float *h, unsigned now, wire_t *out, int slot)
{
    os_xf_t raw, cur;
    float m[3];
    cpc_raw(p, attached, rel, mt, &raw, m);
    if (!os_carry_sample(OS_MOVE_CARRY, 1, &raw, m, h, &p->e.base, &cur)) cur = p->e.base;
    p->box = cur;
    int act = p->actor;
    p->actor = os_carry_actor(OS_MOVE_CARRY, 1, act, &raw, m);
    pc_tick(p, now, out, slot);
    p->actor = act;
}
static void cpc_recv(pc_t *p, int attached, const os_xf_t *rel, const float mt[3], wire_t *in, unsigned now)
{
    os_xf_t raw;
    float m[3];
    cpc_raw(p, attached, rel, mt, &raw, m);
    int act = p->actor;
    p->actor = os_carry_actor(OS_MOVE_CARRY, 1, act, &raw, m);
    pc_recv(p, in, now);
    p->actor = act;
}
static void t_prop_carry_after_put(void)
{
    pc_t a, b;
    wire_t ab = {0}, ba = {0};
    pc_init(&a, 27815.6f, 4165.5f, -29952.4f), pc_init(&b, 27815.6f, 4165.5f, -29952.4f);
    unsigned now = 90000;
    os_xf_t rel = {{-81.2f, -74.4f, 10.5f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    float h[3], mt[3];
    a.actor = OS_ACT_LOCAL;   /* Barry (copy 1) holds it: attached */
    for (int k = 1; k <= 10; k++, now += 100) {
        h[0] = 27815.6f - 300.0f * k / 10, h[1] = 4165.6f, h[2] = -29860.9f;
        mt[0] = h[0] - 75.0f, mt[1] = h[1] + 24.0f, mt[2] = h[2] - 92.0f;
        cpc_tick(&a, 1, &rel, mt, h, now, &ab, 0);
        cpc_recv(&b, 0, &rel, mt, &ab, now), cpc_tick(&b, 0, &rel, mt, NULL, now, &ba, 1);
    }
    CHECK(b.applied >= 5);
    CHECK(dist3(&b.box, &a.box) < 0.01f);
    os_xf_t put = {{27507.7f, 4165.6f, -29952.8f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    a.box = put;   /* put down: free again, the action's actor is still Barry (a.actor stays LOCAL) */
    for (int k = 0; k < 30; k++, now += 100) {
        cpc_tick(&a, 0, &rel, mt, h, now, &ab, 0);
        cpc_recv(&b, 0, &rel, mt, &ab, now), cpc_tick(&b, 0, &rel, mt, NULL, now, &ba, 1);
    }
    CHECK(a.sent_final == 1);             /* the put-down ends with a final rest */
    CHECK(dist3(&b.box, &put) < 0.01f);
    CHECK(b.sent == 0);
    int a_sent = a.sent, a_applied = a.applied;
    b.actor = OS_ACT_LOCAL;   /* Natalia (copy 2) picks it up on her PC and carries it east; on copy 1 the box keeps Barry as its actor */
    for (int k = 1; k <= 10; k++, now += 100) {
        h[0] = 27598.7f + 242.0f * k / 10, h[1] = 4165.6f, h[2] = -29953.0f;
        mt[0] = h[0] - 75.0f, mt[1] = h[1] + 24.0f, mt[2] = h[2];
        cpc_tick(&b, 1, &rel, mt, h, now, &ba, 1);
        cpc_recv(&a, 0, &rel, mt, &ba, now), cpc_tick(&a, 0, &rel, mt, NULL, now, &ab, 0);
        cpc_recv(&b, 1, &rel, mt, &ab, now);
    }
    os_xf_t put2 = {{27766.4f, 4165.6f, -29952.4f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    b.box = put2;
    for (int k = 0; k < 30; k++, now += 100) {
        cpc_tick(&b, 0, &rel, mt, h, now, &ba, 1);
        cpc_recv(&a, 0, &rel, mt, &ba, now), cpc_tick(&a, 0, &rel, mt, NULL, now, &ab, 0);
        cpc_recv(&b, 0, &rel, mt, &ab, now);
    }
    CHECK(a.applied - a_applied >= 5);    /* Barry's PC follows Natalia's carry */
    CHECK(dist3(&a.box, &put2) < 0.01f);  /* and ends where she put it */
    CHECK(a.sent == a_sent);              /* without sending anything back */
    CHECK(b.sent_final == 1);
    /* the rule itself */
    os_xf_t freebox = put;
    CHECK(os_carry_actor(OS_MOVE_CARRY, 1, OS_ACT_LOCAL, &freebox, put.p) == OS_ACT_NONE);
    CHECK(os_carry_actor(OS_MOVE_CARRY, 1, OS_ACT_LOCAL, &rel, put.p) == OS_ACT_LOCAL);
    CHECK(os_carry_actor(OS_MOVE_CARRY, 1, OS_ACT_LOCAL, &rel, NULL) == OS_ACT_LOCAL);
    CHECK(os_carry_actor(OS_MOVE_PRESS, 1, OS_ACT_LOCAL, &freebox, put.p) == OS_ACT_LOCAL);
    CHECK(os_carry_actor(OS_MOVE_CARRY, 0, OS_ACT_REMOTE, &freebox, put.p) == OS_ACT_REMOTE);
}

static void t_prop_conflict(void)
{
    pc_t a, b;
    wire_t ab = {0}, ba = {0};
    pc_init(&a, 0, 0, 0), pc_init(&b, 0, 0, 0);
    unsigned now = 5000;
    /* both humans grab their own copy at the same time: each PC keeps its own human's box while he holds it */
    a.actor = b.actor = OS_ACT_LOCAL;
    for (int k = 0; k < 5; k++, now += 100) {
        a.box.p[0] += 10, b.box.p[0] -= 10;
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    CHECK(a.applied == 0 && b.applied == 0);
    CHECK(a.box.p[0] > 40 && b.box.p[0] < -40);
    /* B lets go first: after A lets go too, A's final REST makes both equal (the last to let go wins) */
    b.actor = OS_ACT_NONE;
    for (int k = 0; k < 25; k++, now += 100) {
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    a.actor = OS_ACT_NONE;
    for (int k = 0; k < 30; k++, now += 100) {
        pc_tick(&a, now, &ab, 0), pc_tick(&b, now, &ba, 1);
        pc_recv(&b, &ab, now), pc_recv(&a, &ba, now);
    }
    CHECK(dist3(&a.box, &b.box) < 0.01f);
}

static void t_prop_wire(void)
{
    os_prop_msg_t m, r;
    memset(&m, 0, sizeof m);
    m.a = 154, m.b = 1, m.c = 4, m.flags = OS_PF_REST | OS_PF_FINAL, m.slot = 1, m.seq = 65535, m.act = 0;
    m.xf.p[0] = 27815.6f, m.xf.p[1] = 4165.4f, m.xf.p[2] = -29952.4f, m.xf.q[1] = 0.7071f, m.xf.q[3] = 0.7071f;
    unsigned char b[64];
    int len = os_prop_pack(&m, b);
    CHECK(len == OS_PROP_LEN);
    CHECK(os_prop_unpack(b, len, &r));
    CHECK(r.a == 154 && r.b == 1 && r.c == 4 && r.flags == m.flags && r.slot == 1 && r.seq == 65535);
    CHECK(r.xf.p[2] == m.xf.p[2] && r.xf.q[1] == m.xf.q[1]);
    CHECK(!os_prop_unpack(b, len - 1, &r));
    float bad = 1.0e30f;
    memcpy(b + 12, &bad, 4);
    CHECK(!os_prop_unpack(b, len, &r));
    /* sequence wrap */
    CHECK(os_seq_newer(1, 65535));
    CHECK(!os_seq_newer(65535, 1));
    CHECK(!os_seq_newer(7, 7));
    os_prop_t e;
    os_xf_t z = {{0, 0, 0}, {0, 0, 0, 1}};
    os_prop_learn(&e, &z);
    CHECK(os_prop_accept(&e, 10, OS_ACT_NONE, 100));
    CHECK(!os_prop_accept(&e, 9, OS_ACT_NONE, 200));     /* an older sample arriving late */
    CHECK(os_prop_accept(&e, 11, OS_ACT_NONE, 300));
    CHECK(!os_prop_accept(&e, 12, OS_ACT_LOCAL, 400));   /* this PC's human holds it */
}

/* ---- G3 / G4: scenario flags ---- */
static void t_sf(void)
{
    unsigned prev[OS_SF_WORDS] = {0}, cur[OS_SF_WORDS] = {0};
    int out[64];
    os_sf_setbit(cur, 5);
    os_sf_setbit(cur, 320);   /* 154: the generator back door (SmSleep at SF[320]) */
    os_sf_setbit(cur, 300);   /* 154: F300_goal_demo, the end of the stage */
    os_sf_setbit(cur, 511);   /* 152: set with StageClear */
    CHECK(os_sf_bit(cur, 320) && !os_sf_bit(cur, 321));
    CHECK((cur[10] & (0x80000000u >> 0)) != 0);              /* flag 320 = word 10, top bit (the game's bit order) */
    int n = os_sf_rising(prev, cur, 0, out, 64);
    CHECK(n == 4);
    int has320 = 0, has511 = 0;
    for (int i = 0; i < n; i++) has320 |= out[i] == 320, has511 |= out[i] == 511;
    CHECK(has320 && has511);
    CHECK(os_sf_index_ok(305));
    CHECK(!os_sf_index_ok(512));
    CHECK(!os_sf_index_ok(-1));
    /* EpisodeFlag[2] and [3]: the two push box checkers of 101 */
    unsigned ep0[OS_SF_WORDS] = {0}, ep1[OS_SF_WORDS] = {0};
    os_sf_setbit(ep1, 2), os_sf_setbit(ep1, 3);
    n = os_sf_rising(ep0, ep1, 1, out, 64);
    CHECK(n == 2 && out[0] == 2 && out[1] == 3);
}

static void t_digest(void)
{
    /* A crosses the 153 -> 151 border first: zone151#0 sets SF[5] inside A's quiet window (absorbed by A's own scan); B's PC never got it in release-020 */
    unsigned a_w[OS_SF_WORDS] = {0}, b_w[OS_SF_WORDS] = {0}, w[OS_SF_WORDS];
    os_sf_setbit(a_w, 5), os_sf_setbit(a_w, 30), os_sf_setbit(b_w, 30);
    int was = 1;
    CHECK(!os_digest_due(1, 1));
    CHECK(os_digest_due(was, 0));
    CHECK(!os_digest_due(0, 0));
    /* pair run osPB 07:16:53 (`work\runs\20261107-070911-osPB`): the 151 baseline was taken while the glue was loading (barrier open 23 s later); the old step dropped the
     * digest at the next scan because the session was not PLAYING. It waits now, and goes out once */
    int pend = 1;
    CHECK(!os_digest_step(&pend, 0) && pend == 1);
    CHECK(!os_digest_step(&pend, 0) && pend == 1);
    CHECK(os_digest_step(&pend, 1) && pend == 0);
    CHECK(!os_digest_step(&pend, 1) && pend == 0);
    pend = 0;
    CHECK(!os_digest_step(&pend, 1));
    unsigned char b[OS_DIGEST_LEN + 8];
    int len = os_digest_pack(151, 0, a_w, b), area = 0, kind = -1;
    CHECK(len == OS_DIGEST_LEN && len <= 96);
    CHECK(os_digest_unpack(b, len, &area, &kind, w) && area == 151 && kind == 0);
    int out[64];
    int n = os_digest_missing(w, b_w, OS_SF_LIMIT, out, 64);
    CHECK(n == 1 && out[0] == 5);
    CHECK(!os_digest_unpack(b, 5, &area, &kind, w));
    b[5] = 40;
    CHECK(!os_digest_unpack(b, len, &area, &kind, w));
    /* B is still in area 153 when A's digest of 151 arrives: kept, applied when B's area turns 151 within 15 s */
    os_pend_t p;
    memset(&p, 0, sizeof p);
    os_pend_store(&p, 151, a_w, 1000);
    CHECK(!os_pend_take(&p, 153, 2000, w));
    CHECK(os_pend_take(&p, 151, 4000, w) && os_sf_bit(w, 5));
    CHECK(!os_pend_take(&p, 151, 4100, w));                 /* taken once */
    os_pend_store(&p, 152, a_w, 1000);
    CHECK(!os_pend_take(&p, 152, 1000 + OS_PEND_MS + 1, w)); /* too old: dropped */
    /* a high flag in a digest: SF[320] of 154 */
    unsigned c_w[OS_SF_WORDS] = {0};
    os_sf_setbit(c_w, 320);
    n = os_digest_missing(c_w, b_w, OS_SF_LIMIT, out, 64);
    CHECK(n == 1 && out[0] == 320);
}

/* 0.3.2 (pair run g032g4g, 2026-11-14): the guest pulled the torture lever (101,2,1) uSm1840 and the host's DOOR replay (a bare ChangeAction to 1 = OnMove) crashed
 * (AV exe+3c4179: cSmLeverAction OnMove start reads the pulling character without a null check when the class id is 0x840). The classes come from the game data
 * (work\fix032\lever_units.txt: every lever set info of stages 100-799 and its mUnitClass): uSm1840 x14, uSm1773 x7 (a uSmLever too, but not 0x840: null-safe),
 * uSm1842 x1 (uSmLeverOnOff: its OnMove / OffMove read the character unconditionally), uSm1897 x10 (the crane levers of 451: null-safe).
 * Built with -DOS_MODEL_BEFORE_LEVER (every lever is a plain set model, every action replayed) the checks of the crashing classes fail. */
static void t_levers(void)
{
    const char *l1840 = "vtable exe+ef4a10, DTI 0157398c: uSm1840(4390) : uSmLever(4390) : uSmLeverBase(4380) : uSetModel(4350)";   /* (101,2,1) torture lever, (300,1,8), (452,0,14), ... */
    const char *l1773 = "vtable exe+ef3b20, DTI 01575a2c: uSm1773(4390) : uSmLever(4390) : uSmLeverBase(4380) : uSetModel(4350)";   /* (101,2,10) power lever, (452,0,6), (455,10,9), ... */
    const char *l1842 = "vtable exe+ef5c00, DTI 01573ca4: uSm1842(43a0) : uSmLeverOnOff(43a0) : uSmLeverBase(4380) : uSetModel(4350)";   /* (300,4,1) */
    const char *l1897 = "vtable exe+ef6d00, DTI 01575e8c: uSm1897(43c0) : uSmLeverCrane(43c0) : uSmLeverBase(4380) : uSetModel(4350)";   /* (451,41,1..10) */
    int k1840 = os_kind_of(l1840), k1842 = os_kind_of(l1842), k1773 = os_kind_of(l1773), k1897 = os_kind_of(l1897);
    /* the pull and the push-back are not replayed for the crashing classes (the host of g032g4g would not crash) */
    CHECK(!os_door_apply(k1840, 1, OS_ACT_NONE));
    CHECK(!os_door_apply(k1840, 3, OS_ACT_NONE));
    CHECK(!os_door_apply(k1842, 1, OS_ACT_NONE));
    CHECK(!os_door_apply(k1842, 3, OS_ACT_NONE));
    /* the end poses are replayed (they need no character): the lever moves on both PCs */
    CHECK(os_door_apply(k1840, 2, OS_ACT_NONE));
    CHECK(os_door_apply(k1840, 0, OS_ACT_NONE));
    CHECK(os_door_apply(k1840, 4, OS_ACT_NONE));
    CHECK(os_door_apply(k1842, 2, OS_ACT_NONE));
    CHECK(os_door_apply(k1842, 0, OS_ACT_NONE));
    /* the presser's PC still sends every step (the receiver filters) */
    CHECK(os_door_send(k1840, 1, OS_ACT_LOCAL, 2));
    CHECK(os_door_send(k1840, 2, OS_ACT_LOCAL, 2));
    /* the null-safe lever classes and everything else stay exactly as before */
    CHECK(k1773 == OS_PLAIN && os_door_apply(k1773, 1, OS_ACT_NONE));
    CHECK(k1897 == OS_PLAIN && os_door_apply(k1897, 1, OS_ACT_NONE));
    CHECK(os_kind_of(CH_CELL) == OS_PLAIN && os_door_apply(os_kind_of(CH_CELL), 1, OS_ACT_NONE));
    CHECK(!os_is_coop(k1840) && !os_is_move(k1840));
}

/* 0.3.2 audit of the hand-operated set models (every set-model action class that sends a player event; decompiled, notes guest-interaction.md 7f): besides the levers
 * two classes read the operating character with no null check in an action start: uSmBarBoard (Break 1) and uSmDrilledRock (Breaking 1, Cancel 3). Their other steps
 * (Wait, BreakFinish, Broken / Wait, Broken) need no character and stay replayed. Built with -DOS_MODEL_BEFORE_OPS (both plain) the checks of the skipped steps fail. */
/* wooden boxes: only the break class, only action 1, and never twice */
static void t_box_break(void)
{
    CHECK(os_act_class_allow(0x1576D08u, 1));
    CHECK(!os_act_class_allow(0x1576D08u, 0) && !os_act_class_allow(0x1576D08u, 2) && !os_act_class_allow(0x1576D08u, (int)0x80000000u));
    CHECK(!os_act_class_allow(0x1576CE8u, 1) && !os_act_class_allow(0, 1) && !os_act_class_allow(0x1576D09u, 1));   /* the box's Wait, unknown, a neighbour */
    CHECK(!os_box_stale(0x1576D08u, 0, 0) && !os_box_stale(0x1576D08u, 0, 0x40000000u));
    CHECK(os_box_stale(0x1576D08u, 1, 0) && os_box_stale(0x1576D08u, 0, 0x80000000u));
    CHECK(!os_box_stale(0x156CEC0u, 1, 0x80000000u));
}

/* glass: a received 2 on a whole pane runs Break, and Break's own step to 2 stays here */
static void t_window(void)
{
    CHECK(os_window_act(0x1570D7Cu, 2, 0, 0) == 1 && os_window_act(0x1570D7Cu, 2, 4, 0) == 1);
    CHECK(os_window_act(0x1570D7Cu, 2, 0, 1) == 2 && os_window_act(0x1570D7Cu, 2, 3, 0) == 2 && os_window_act(0x1570D7Cu, 2, 1, 0) == 2);
    CHECK(os_window_act(0x1570D7Cu, 4, 0, 0) == 4 && os_window_act(0x1570D7Cu, 0, 4, 0) == 0);
    CHECK(os_window_act(0x1570D1Cu, 2, 0, 0) == 2 && os_window_act(0, 2, 0, 0) == 2);   /* other set models keep their 2 */
    CHECK(os_window_echo(1, 1, 2));
    CHECK(!os_window_echo(0, 1, 2) && !os_window_echo(1, 0, 2) && !os_window_echo(1, 1, 3));
}

static void t_operated(void)
{
    const char *board = "vtable exe+ee1520, DTI 0156a2dc: uSm1826(43a0) : uSmBarBoard(43a0) : uSetModel(4350)";       /* (100,0,16), (101,1,4), (203,0,9), ... 9 layouts */
    const char *rock = "vtable exe+f0f800, DTI 0156e004: uSm1813(43c0) : uSmDrilledRock(43c0) : uSetModel(4350)";     /* (201,0,0), (201,0,1), (203,0,0), ... 8 layouts */
    int kb = os_kind_of(board), kr = os_kind_of(rock);
    for (int a = 0; a <= 8; a++) CHECK(os_door_apply(kb, a, OS_ACT_NONE) == (a != 4));   /* 4 = Break, the only class that dereferences the breaker */
    CHECK(!os_door_apply_safe(board, kb, 4, OS_ACT_NONE));   /* the partner's crash: (100,0,16) action 0 -> 4 */
    CHECK(os_door_apply_safe(board, kb, 5, OS_ACT_NONE) && os_door_apply_safe(board, kb, 8, OS_ACT_NONE));   /* the rest of the measured sequence still lands */
    CHECK(!os_door_apply(kr, 1, OS_ACT_NONE));   /* Breaking */
    CHECK(!os_door_apply(kr, 3, OS_ACT_NONE));   /* Cancel */
    CHECK(os_door_apply(kr, 0, OS_ACT_NONE) && os_door_apply(kr, 2, OS_ACT_NONE));
    CHECK(os_door_send(kb, 1, OS_ACT_LOCAL, 2) && os_door_send(kr, 1, OS_ACT_LOCAL, 2));   /* the breaking PC still sends every step */
    CHECK(!os_is_coop(kb) && !os_is_move(kb) && !os_is_coop(kr) && !os_is_move(kr));
    /* the lever rule is unchanged by this: uSm1840 still skips 1 and 3 only */
    int kl = os_kind_of("x: uSm1840(4390) : uSmLever(4390) : uSmLeverBase(4380)");
    CHECK(!os_door_apply(kl, 1, OS_ACT_NONE) && !os_door_apply(kl, 3, OS_ACT_NONE) && os_door_apply(kl, 2, OS_ACT_NONE));
}

/* 0.3.6 (issues #2 / #3 of the public repo = the real logs of issue #1, mod 0.3.5): the host used the weapon bench uSm1857 (100,9,0) (uSmRemodelTable: actions 0 Wait, 1 Remodel) and the guest
 * applied the DOOR event as a bare ChangeAction(1): cSmRemodelTableAction Start (0x7FF910) calls the player-number getter 0x6FCDB0 on the action's user (null) = AV exe+2fcdb0 read 0x790C, 12 ms after
 * `DOOR applied: uSm1857(4380) layout (100,9,0) action 0 -> 1`. The bench is each human's own screen: not sent, not replayed (neither 1 nor 0). Built with -DOS_MODEL_BEFORE_REMODEL (a plain set
 * model) the checks fail. uSm1771 is the other uSmRemodelTable class of the game. */
static void t_remodel(void)
{
    const char *b1857 = "vtable exe+f72620, DTI 0157691c: uSm1857(4380) : uSmRemodelTable(4380) : uSetModel(4350)";   /* (100,9,0) */
    const char *b1771 = "vtable exe+f70000, DTI 0157695c: uSm1771(4380) : uSmRemodelTable(4380) : uSetModel(4350)";
    int k1857 = os_kind_of(b1857), k1771 = os_kind_of(b1771);
    CHECK(k1857 == OS_REMODEL_OP && k1771 == OS_REMODEL_OP);
    CHECK(!os_is_coop(k1857) && !os_is_move(k1857));
    /* nothing of the bench goes over the wire, whoever used it */
    CHECK(!os_door_send(k1857, 1, OS_ACT_LOCAL, 2) && !os_door_send(k1857, 0, OS_ACT_LOCAL, 2) && !os_door_send(k1857, 1, OS_ACT_NONE, 0));
    /* a DOOR event of an older sender (0.3.5 still sends it) is refused on every action, so the guest of the logs would live */
    CHECK(!os_door_apply(k1857, 1, OS_ACT_NONE) && !os_door_apply(k1857, 1, OS_ACT_LOCAL) && !os_door_apply(k1857, 0, OS_ACT_NONE) && !os_door_apply(k1857, 0, OS_ACT_LOCAL));
    CHECK(!os_door_apply(k1771, 1, OS_ACT_NONE) && !os_door_apply(k1771, 0, OS_ACT_NONE));
    /* a class whose name merely contains the words stays what it was; the neighbours of the bench are unchanged */
    CHECK(os_kind_of("x: uSmRemodelTableX(4380) : uSetModel(4350)") == OS_PLAIN);
    CHECK(os_kind_of("x: uSm1873(4370) : uSmSurveillanceCamera(4370) : uSetModel(4350)") == OS_PLAIN);
    CHECK(os_kind_of("x: uSm0453(43e0) : uSmSlideDoor(43e0) : uSmDoor(43e0) : uSetModel(4350)") == OS_PLAIN);
    CHECK(os_door_apply(OS_PLAIN, 1, OS_ACT_NONE) && os_door_send(OS_PLAIN, 1, OS_ACT_NONE, 0));
    CHECK(os_kind_of("x: uSm1840(4390) : uSmLever(4390) : uSmLeverBase(4380)") == OS_LEVER_OP);
}

/* Wave 7 (live_ep1_crash_2026-12-28): uSm0140(43e0) layout (100,160,108) action 1 -> 5 crashed with AV exe+37c915 (read 0, eax=0 esi=0, 3 ms after DOOR applied).
 * uSm0140.arc contains break/force sounds, sm0000PlA/CoA interaction banks, and 3 camera FSMs. Skip bare ChangeAction(5); allow other poses and neighbours. */
static void t_door140(void)
{
    const char *d140 = "vtable exe+f10000, DTI 01570000: uSm0140(43e0) : uSmDoor(43e0) : uSetModel(4350)";
    int k = os_kind_of(d140);
    CHECK(k == OS_DOOR_BREAK_OP);
    CHECK(!os_is_coop(k) && !os_is_move(k));
    CHECK(!os_door_apply(k, 5, OS_ACT_NONE) && !os_door_apply(k, 5, OS_ACT_LOCAL));
    CHECK(os_door_apply(k, 0, OS_ACT_NONE) && os_door_apply(k, 1, OS_ACT_NONE) && os_door_apply(k, 2, OS_ACT_NONE) && os_door_apply(k, 3, OS_ACT_NONE));
    CHECK(os_door_send(k, 5, OS_ACT_LOCAL, 2) && os_door_send(k, 1, OS_ACT_LOCAL, 2));
    CHECK(os_kind_of("x: uSm0140X(43e0) : uSetModel(4350)") == OS_PLAIN);
    CHECK(os_kind_of("x: uSm0453(43e0) : uSmSlideDoor(43e0) : uSmDoor(43e0) : uSetModel(4350)") == OS_PLAIN);
}

/* Wave 8 systemic fail-closed allowlist (live_ep1_playtest2_2026-12-28): uSm4005(4370) layout (100,0,4) action 0 -> 1 crashed with
 * AV 0x006FCDB0 (read 0x790C, ecx=0, actor=NULL) despite a 3-entry .arc. Unknown uSm* classes must fail closed unless proven live. */
static void t_allowlist(void)
{
    const char *s4005 = "vtable exe+f20000, DTI 01570001: uSm4005(4370) : uSetModel(4350)";
    const char *s9999 = "vtable exe+f20000, DTI 01570002: uSm9999(4370) : uSetModel(4350)";
    const char *s0453 = "vtable exe+f20000, DTI 01570003: uSm0453(43e0) : uSmSlideDoor(43e0) : uSmDoor(43e0)";
    const char *s1873 = "vtable exe+f20000, DTI 01570004: uSm1873(4370) : uSmSurveillanceCamera(4370)";
    const char *s1851 = "vtable exe+f20000, DTI 01570005: uSm1851(4360) : uSetModel(4350)";
    const char *s1810 = "vtable exe+f20000, DTI 01570006: uSm1810(4360) : uSetModel(4350)";
    const char *s1880 = "vtable exe+f20000, DTI 01570007: uSm1880(4380) : uSetModel(4350)";
    const char *s0140 = "vtable exe+f20000, DTI 01570008: uSm0140(43e0) : uSmDoor(43e0)";
    const char *s8610 = "vtable exe+f20000, DTI 01570009: uSm8610(4620) : uSetModel(4350)";
    CHECK(!os_door_apply_safe(s4005, os_kind_of(s4005), 1, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s4005, os_kind_of(s4005), 0, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s9999, os_kind_of(s9999), 1, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(NULL, OS_PLAIN, 1, OS_ACT_NONE));
    CHECK(os_door_apply_safe(s0453, os_kind_of(s0453), 1, OS_ACT_NONE) && os_door_apply_safe(s0453, os_kind_of(s0453), 18, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s0453, os_kind_of(s0453), 19, OS_ACT_NONE));
    CHECK(os_door_apply_safe(s1873, os_kind_of(s1873), 0, OS_ACT_NONE) && os_door_apply_safe(s1873, os_kind_of(s1873), 1, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s1873, os_kind_of(s1873), 2, OS_ACT_NONE));
    CHECK(os_door_apply_safe(s1851, os_kind_of(s1851), 1, OS_ACT_NONE) && os_door_apply_safe(s1851, os_kind_of(s1851), 2, OS_ACT_NONE));
    CHECK(os_door_apply_safe(s1810, os_kind_of(s1810), 0, OS_ACT_NONE) && os_door_apply_safe(s1810, os_kind_of(s1810), 2, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s1880, os_kind_of(s1880), 1, OS_ACT_NONE) && os_door_apply_safe(s1880, os_kind_of(s1880), 2, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s0140, os_kind_of(s0140), 5, OS_ACT_NONE) && !os_door_apply_safe(s0140, os_kind_of(s0140), 1, OS_ACT_NONE) && os_door_apply_safe(s0140, os_kind_of(s0140), 2, OS_ACT_NONE));
    CHECK(!os_door_apply_safe(s8610, os_kind_of(s8610), 1, OS_ACT_NONE) && os_door_apply_safe(s8610, os_kind_of(s8610), 2, OS_ACT_NONE));
}

/* playtest 2026-12-28: an ordinary door opened by hand (action 4) was dropped by the class + action list; the rule by the action's class lets it through */
static void t_actclass(void)
{
    static const int open[4] = {4, 13, 14, 17};
    for (int i = 0; i < 4; i++) CHECK(os_act_class_allow(0x156CEC0u, open[i]));
    CHECK(os_act_class_allow(0x156CFC4u, 2));
    for (int a = -1; a <= 32; a++) {
        CHECK(os_act_class_allow(0x156CEC0u, a) == (a == 4 || a == 13 || a == 14 || a == 17));
        CHECK(os_act_class_allow(0x156CFC4u, a) == (a == 2));
    }
    CHECK(!os_act_class_allow(0x156CFA4u, 5));   /* OpenKick: AV exe+37c915 without an actor */
    CHECK(!os_act_class_allow(0x156CFA4u, 4));
    CHECK(!os_act_class_allow(0, 4));
    CHECK(!os_act_class_allow(0, 2));
    CHECK(!os_act_class_allow(0x156B824u, 4));
    CHECK(!os_act_class_allow(0x156CEC0u, (int)0x80000000u));
    CHECK(!os_act_class_allow(0x156CFC4u, (int)0x80000000u));
    /* the door never goes back: an opening for a copy that is open / opening is not applied */
    CHECK(os_open_stale(0x156CEC0u, 2));
    for (int i = 0; i < 4; i++) CHECK(os_open_stale(0x156CEC0u, open[i]));
    CHECK(!os_open_stale(0x156CEC0u, 0));
    CHECK(!os_open_stale(0x156CEC0u, 1));
    CHECK(!os_open_stale(0x156CFC4u, 4));   /* the open pose itself still follows */
    CHECK(!os_open_stale(0, 2));
}

/* Bug 3 (shelf ambush uSm1871 (100,14,0) + uEm1100 (100,140,0) + Moira sDemo slot 4 trap):
 * built with -DOS_MODEL_BEFORE_SHELF the three guards return 0 and these checks must fail. */
static void t_shelf_ambush(void)
{
    /* 1. PROP lock on uSm1871 (100,14,0) once act >= 5 or SF[206] == 1 */
    CHECK(!os_prop_shelf_locked(100, 14, 0, 0, 0));
    CHECK(!os_prop_shelf_locked(100, 14, 0, 1, 0));
    CHECK(!os_prop_shelf_locked(100, 14, 0, 4, 0));
    CHECK(os_prop_shelf_locked(100, 14, 0, 5, 0));
    CHECK(os_prop_shelf_locked(100, 14, 0, 6, 0));
    CHECK(os_prop_shelf_locked(100, 14, 0, 7, 0));
    CHECK(os_prop_shelf_locked(100, 14, 0, 8, 0));
    CHECK(os_prop_shelf_locked(100, 14, 0, 0, 1));
    CHECK(os_prop_shelf_locked(100, 14, 0, 1, 1));
#ifndef OS_MODEL_BEFORE_SHELF
    CHECK(os_prop_shelf_locked(100, 14, 0, 7, 0));
#endif
    for (int act = 0; act <= 8; act++) CHECK(!os_prop_shelf_locked(100, 14, 0, act, 2));   /* over: an ordinary shelf again, also where action 7 hangs */
    /* Other OS_MOVE_PRESS boxes are completely unaffected */
    CHECK(!os_prop_shelf_locked(101, 3, 3, 5, 1));
    CHECK(!os_prop_shelf_locked(151, 3, 4, 6, 1));
    CHECK(!os_prop_shelf_locked(100, 14, 1, 5, 1));

    /* 2. Client replica protection for uEm1100 (100,140,0) during uSm1871 act 5/6 */
    CHECK(os_shelf_enemy_scripted(100, 140, 0, 5));
    CHECK(os_shelf_enemy_scripted(100, 140, 0, 6));
    CHECK(!os_shelf_enemy_scripted(100, 140, 0, 0));
    CHECK(!os_shelf_enemy_scripted(100, 140, 0, 1));
    CHECK(!os_shelf_enemy_scripted(100, 140, 0, 4));
    CHECK(!os_shelf_enemy_scripted(100, 140, 0, 7));
    CHECK(!os_shelf_enemy_scripted(100, 140, 0, 8));
    CHECK(!os_shelf_enemy_scripted(100, 116, 0, 5));
    CHECK(!os_shelf_enemy_scripted(100, 140, 1, 5));

    /* 3. Bounded 15s no-holder safety escape (Moira uSm1871 trap), normal grabs and real cutscenes untouched */
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 14999u, 1, 0));
    CHECK(os_hold_no_holder_escape(1, 0, 0, 0, 15000u, 1, 0));
    CHECK(os_hold_no_holder_escape(1, 0, 0, 0, 20000u, 1, 0));
    CHECK(!os_hold_no_holder_escape(0, 0, 0, 0, 20000u, 1, 0));   /* not held */
    CHECK(!os_hold_no_holder_escape(1, 1, 0, 0, 20000u, 1, 0));   /* normal enemy grab: holder found */
    CHECK(!os_hold_no_holder_escape(1, 0, 1, 0, 20000u, 1, 0));   /* normal enemy grab: holder was seen */
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 1, 20000u, 1, 0));   /* real uSmPlayerDemo cutscene running */
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 20000u, 0, 0));   /* retry cooldown active */
}

static void t_shelf_scene(void)
{
    /* the client's replica the shelf sequence drives runs its own AI and still reports the partner's blows */
    CHECK(os_replica_ai_plan(1) == (OS_AI_MHIT | OS_AI_RUN));
    CHECK(os_replica_ai_plan(0) == (OS_AI_MHIT | OS_AI_SKIP));

    /* the no-holder escape does not cut the 21..24 s shelf scene */
    os_shelf_scene_t s = {0};
    CHECK(os_shelf_scene_step(&s, 100, 1, 0, 1000u));
    CHECK(!os_shelf_scene_step(&s, 100, 0, 0, 1000u));
    CHECK(!os_shelf_scene_step(&s, 101, 1, 0, 1000u));
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 15000u, 1, 1));
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 24000u, 1, 1));
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 44999u, 1, 1));
    CHECK(os_hold_no_holder_escape(1, 0, 0, 0, 45000u, 1, 1));   /* safety cap */
    CHECK(os_no_holder_escape_ms(0) == 15000u);

    /* held 22 s when SF[207] rises: the stock releases her, the escape waits 5 s more */
    s = (os_shelf_scene_t){0};
    CHECK(os_shelf_scene_step(&s, 100, 1, 0, 22000u));
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 22000u, 1, os_shelf_scene_step(&s, 100, 1, 1, 22000u)));
    CHECK(!os_hold_no_holder_escape(1, 0, 0, 0, 26999u, 1, os_shelf_scene_step(&s, 100, 1, 1, 26999u)));
    CHECK(os_hold_no_holder_escape(1, 0, 0, 0, 27000u, 1, os_shelf_scene_step(&s, 100, 1, 1, 27000u)));
    CHECK(!os_shelf_scene_step(&s, 100, 1, 1, 22000u));   /* over stays over, also after a whole turn of the tick */

    /* across the tick wrap */
    s = (os_shelf_scene_t){0};
    CHECK(os_shelf_scene_step(&s, 100, 1, 1, 0xFFFFF000u));
    CHECK(os_shelf_scene_step(&s, 100, 1, 1, 903u));
    CHECK(!os_shelf_scene_step(&s, 100, 1, 1, 904u));

    /* another area or SF[206] off starts over */
    CHECK(!os_shelf_scene_step(&s, 101, 1, 1, 2000u));
    CHECK(os_shelf_scene_step(&s, 100, 1, 1, 3000u));
    CHECK(!os_shelf_scene_step(&s, 100, 0, 1, 3001u));
    CHECK(os_shelf_scene_step(&s, 100, 1, 1, 9000u));
}

/* action 6 -> 7 where Claire is a puppet */
static void t_shelf_end(void)
{
    CHECK(os_shelf_end_news(OS_SHELF_A, OS_SHELF_B, OS_SHELF_C, 7));
    CHECK(!os_shelf_end_news(OS_SHELF_A, OS_SHELF_B, OS_SHELF_C, 6) && !os_shelf_end_news(OS_SHELF_A, OS_SHELF_B, OS_SHELF_C, 0));
    CHECK(!os_shelf_end_news(OS_SHELF_ENEMY_A, OS_SHELF_ENEMY_B, OS_SHELF_ENEMY_C, 7));
    const os_shelf_end_in ok = {.area = 100, .coop = 1, .sf206 = 1, .peer_end = 1, .act = 6, .me_moira = 1, .claire_puppet = 1};
    int done = 0;
    CHECK(os_shelf_end_step(&done, &ok) == 1);
    CHECK(!os_shelf_end_step(&done, &ok));   /* once per scene */
    os_shelf_end_in in = ok;
    done = 0, in.peer_end = 0;
    CHECK(!os_shelf_end_step(&done, &in));   /* the partner has not got there, SF[207] off */
    in.sf207 = 1;
    CHECK(os_shelf_end_step(&done, &in) == 1);   /* the fallback: an older partner */
#define DENY(field, value) done = 0, in = ok, in.field = value; CHECK(!os_shelf_end_step(&done, &in))
    DENY(area, 101);
    DENY(coop, 0);
    DENY(sf206, 0);
    DENY(act, 5);   /* never turned: SF[207] releases her as before */
    DENY(act, 7);
    DENY(act, 0);   /* the shelf has left the scene */
    DENY(act, 1);
    DENY(me_moira, 0);
    DENY(claire_puppet, 0);
#undef DENY
    /* 0.3.9 playtest: act 6, the partner's news, the zombie left at 154 hp on this PC */
    done = 0, in = ok, in.zombie_hp = 154;
    CHECK(os_shelf_end_step(&done, &in) == 1);
    done = 0;
    CHECK(os_shelf_end_step(&done, &ok) == 1);
    in = ok, in.sf206 = 0;
    CHECK(!os_shelf_end_step(&done, &in));
    CHECK(os_shelf_end_step(&done, &ok) == 1);

    /* Moira's way out does not look at the shelf's action: SF[207] plus 5 s, then the 15 s escape, with the shelf left in 6 or 7 */
    os_shelf_scene_t sc = {0};
    CHECK(os_shelf_scene_step(&sc, 100, 1, 1, 1000) == 1);
    CHECK(os_shelf_scene_step(&sc, 100, 1, 1, 1000 + OS_SHELF_END_GRACE_MS) == 0);
    CHECK(os_hold_no_holder_escape(1, 0, 0, 0, os_no_holder_escape_ms(0), 1, 0));
}

static void t_view_back(void)
{
    const unsigned shelf[4] = {0, 0x30, 0, 0};
    CHECK(os_view_who(0x10, 0x10, 0x20, shelf) == OS_VIEW_MINE && os_view_who(0x20, 0x10, 0x20, shelf) == OS_VIEW_PARTNER);
    CHECK(os_view_who(0x30, 0x10, 0x20, shelf) == OS_VIEW_SHELF && os_view_who(0x40, 0x10, 0x20, shelf) == OS_VIEW_OTHER);
    CHECK(os_view_who(0, 0, 0, shelf) == OS_VIEW_OTHER);
    const os_view_back_in stuck = {.area = 100, .coop = 1, .sf206 = 1, .sf207 = 1, .act = 6, .who = OS_VIEW_PARTNER};
    os_view_back_t v = {0};
    CHECK(!os_view_back_step(&v, &stuck, 1000));   /* SF[207] just came on */
    CHECK(!os_view_back_step(&v, &stuck, 1000 + OS_VIEW_SF207_MS));
    CHECK(os_view_back_step(&v, &stuck, 1000 + OS_VIEW_SF207_MS + OS_VIEW_SETTLE_MS) == 1);   /* 0.3.9: left on Claire with the shelf in 6 */
    os_view_back_in in = stuck;
    in.sf207 = 0, in.act = 0;   /* the shelf has left the scene */
    memset(&v, 0, sizeof v);
    CHECK(!os_view_back_step(&v, &in, 1000));   /* never saw the scene */
    os_view_back_in six = in;
    six.act = 6;
    CHECK(!os_view_back_step(&v, &six, 2000) && !os_view_back_step(&v, &six, 60000));   /* in the scene: never */
    CHECK(!os_view_back_step(&v, &in, 61000));
    CHECK(os_view_back_step(&v, &in, 61000 + OS_VIEW_SETTLE_MS) == 1);
#define KEPT(field, value) do { os_view_back_in k = in; k.field = value; os_view_back_t s = {.armed = 1}; CHECK(!os_view_back_step(&s, &k, 1000) && !os_view_back_step(&s, &k, 9000)); } while (0)
    KEPT(busy, 1);
    KEPT(who, OS_VIEW_MINE);
    KEPT(who, OS_VIEW_OTHER);
    KEPT(act, 7);
    KEPT(area, 101);
    KEPT(coop, 0);
    KEPT(sf206, 0);
#undef KEPT
}

/* playtest 2026-12-29 18:38: SF[206] 13.198, SF[207] 36.082, Claire pushes the shelf on from 39.849: the other PC has to follow */
static void t_shelf_after(void)
{
    os_shelf_scene_t s = {0};
    int in = os_shelf_scene_step(&s, 100, 0, 0, 13000);
    CHECK(os_shelf_phase(&s, in) == 0);
    for (unsigned t = 13198; t < 36082; t += 500) {
        in = os_shelf_scene_step(&s, 100, 1, 0, t);
        CHECK(os_shelf_phase(&s, in) == 1 && os_prop_shelf_locked(100, 14, 0, 6, os_shelf_phase(&s, in)));
    }
    in = os_shelf_scene_step(&s, 100, 1, 1, 36082);
    CHECK(os_shelf_phase(&s, in) == 0 && os_prop_shelf_locked(100, 14, 0, 7, 0));
    in = os_shelf_scene_step(&s, 100, 1, 1, 39849);
    CHECK(!os_prop_shelf_locked(100, 14, 0, 1, os_shelf_phase(&s, in)));   /* the PC that pushes: sent */
    in = os_shelf_scene_step(&s, 100, 1, 1, 36082 + OS_SHELF_END_GRACE_MS);
    CHECK(os_shelf_phase(&s, in) == 2 && !os_prop_shelf_locked(100, 14, 0, 6, 2));   /* the other one, its own copy still in 6 */
    CHECK(os_shelf_zombie_left(2, 1, 1, 188));
    CHECK(!os_shelf_zombie_left(1, 1, 1, 188) && !os_shelf_zombie_left(0, 1, 1, 188) && !os_shelf_zombie_left(2, 0, 1, 188) && !os_shelf_zombie_left(2, 1, 0, 188) && !os_shelf_zombie_left(2, 1, 1, 0));
}

/* the same playtest: Moira's PC stayed on Claire's camera from 18:38:44 to 18:45:38 with Moira walking about */
static void t_view_free(void)
{
    os_view_free_t v = {0};
    unsigned t = 1000, first = 0;
    int n = 0;
    for (; t < 5000 && !n; t += 16) n = os_view_free_step(&v, 1, OS_VIEW_PARTNER, 1, 0, t), first = t;
    CHECK(n == 1 && first >= 1000 + OS_VIEW_FREE_MS && first < 1100 + OS_VIEW_FREE_MS);
    for (n = 0; t < 9000 && !n; t += 16) n = os_view_free_step(&v, 1, OS_VIEW_PARTNER, 1, 0, t);
    CHECK(n == 2);   /* still there: by force */
    CHECK(!os_view_free_step(&v, 1, OS_VIEW_MINE, 1, 0, t) && v.tries == 0 && v.walked == 0);
    /* seven minutes of short walks count, standing does not */
    memset(&v, 0, sizeof v), n = 0;
    for (t = 1000; t < 420000; t += 50) n |= os_view_free_step(&v, 1, OS_VIEW_PARTNER, 0, 0, t);
    CHECK(!n);
    for (; t < 440000 && !n; t += 50) n = os_view_free_step(&v, 1, OS_VIEW_SHELF, t % 1000 < 200, 0, t);
    CHECK(n == 1);
    /* a hitch is not a walk; another camera (a scene's) only right after the shelf */
    memset(&v, 0, sizeof v);
    CHECK(!os_view_free_step(&v, 1, OS_VIEW_PARTNER, 1, 0, 1000) && !os_view_free_step(&v, 1, OS_VIEW_PARTNER, 1, 0, 9000));
    memset(&v, 0, sizeof v), n = 0;
    for (t = 1000; t < 60000; t += 16) n |= os_view_free_step(&v, 1, OS_VIEW_OTHER, 1, 0, t) | os_view_free_step(&v, 1, OS_VIEW_MINE, 1, 1, t);
    CHECK(!n);
    for (; t < 65000 && !n; t += 16) n = os_view_free_step(&v, 1, OS_VIEW_OTHER, 1, 1, t);
    CHECK(n == 1);
    memset(&v, 0, sizeof v), n = 0;
    for (t = 1000; t < 9000; t += 16) n |= os_view_free_step(&v, 0, OS_VIEW_PARTNER, 1, 0, t);
    CHECK(!n);
}

/* playtest 2026-12-29 20:51, Claire's actions and body motions as Moira's PC received them */
static void t_shelf_zombie(void)
{
    static const struct { unsigned act, mot; int want; } run[] = {
        {0x80000000u, 0x0F0A, OS_SZ_NONE}, {226, 0x0F0E, OS_SZ_NONE}, {230, 0x0F1C, OS_SZ_NONE}, {230, 0x0F1C, OS_SZ_NONE}, {229, 0x0F0E, OS_SZ_FINISH}, {229, 0x0F0E, OS_SZ_NONE},
        {229, 0x0F20, OS_SZ_NONE}, {229, 0x0F20, OS_SZ_NONE}, {229, 0x0F0E, OS_SZ_REMOVE}, {229, 0x0F0E, OS_SZ_NONE}, {0x80000000u, 0x0F0E, OS_SZ_NONE}};
    os_shelf_zombie_t z = {0};
    const os_shelf_zombie_in on = {.scene = 1, .me_moira = 1, .claire_puppet = 1, .zombie = 1, .owner_act = 229, .owner_mot = 0x0F20};
    for (unsigned i = 0; i < sizeof run / sizeof *run; i++) {
        os_shelf_zombie_in in = on;
        in.owner_act = run[i].act, in.owner_mot = run[i].mot;
        CHECK(os_shelf_zombie_step(&z, &in) == run[i].want);
    }
    /* seized, freed, seized again, then the finish; the samples of the end lost: her lifting the shelf takes it away */
    memset(&z, 0, sizeof z);
    os_shelf_zombie_in in = on;
    in.owner_act = 228, in.owner_mot = 0x0F1E;
    CHECK(os_shelf_zombie_step(&z, &in) == OS_SZ_SEIZE && !os_shelf_zombie_step(&z, &in));
    in.owner_act = 226;
    CHECK(!os_shelf_zombie_step(&z, &in));
    in.owner_act = 228;
    CHECK(os_shelf_zombie_step(&z, &in) == OS_SZ_SEIZE);
    CHECK(os_shelf_zombie_step(&z, &on) == OS_SZ_FINISH);
    in = on, in.peer_end = 1, in.owner_act = 0x80000000u, in.owner_mot = 0x0F28;
    CHECK(os_shelf_zombie_step(&z, &in) == OS_SZ_REMOVE && !os_shelf_zombie_step(&z, &in));
    in.scene = 0;
    CHECK(!os_shelf_zombie_step(&z, &in) && !z.gone && os_shelf_zombie_step(&z, &on) == OS_SZ_FINISH);   /* a retry */
#define NEVER(field) do { os_shelf_zombie_t s = {0}; os_shelf_zombie_in k = on; k.field = 0; k.peer_end = 1; CHECK(!os_shelf_zombie_step(&s, &k)); } while (0)
    NEVER(scene);
    NEVER(me_moira);   /* Claire's own PC: the stock does it */
    NEVER(claire_puppet);
    NEVER(zombie);
#undef NEVER
}

/* the same playtest: after the shelf Moira stood and aimed with Claire's camera on her screen */
/* Claire's PC after the atrium scene: viewport 0 right, viewport 1 on with Moira's camera */
static void t_view_second(void)
{
    os_view_second_t v = {0};
    os_view_second_in in = {.coop = 1, .scene = 1, .cam = 1, .shown = 1};
    int n = 0;
    for (unsigned t = 1000; t < 16000; t += 16) n += os_view_second_step(&v, &in, t);
    CHECK(!n);   /* the scene itself uses both viewports */
    in.scene = 0;
    CHECK(!os_view_second_step(&v, &in, 16000) && !os_view_second_step(&v, &in, 16000 + OS_VIEW_SECOND_MS - 1) && os_view_second_step(&v, &in, 16000 + OS_VIEW_SECOND_MS));
    in.cam = in.shown = 0;
    for (unsigned t = 17000; t < 40000; t += 16) n += os_view_second_step(&v, &in, t);
    CHECK(!n);   /* the normal view, a grab, the shelf event: viewport 1 is empty there */
    in.cam = 1;
    for (unsigned t = 40000; t < 60000; t += 16) in.scene = (t / 16) % 10 == 0, n += os_view_second_step(&v, &in, t);
    CHECK(!n);   /* scenes in a chain: a gap shorter than the wait is not the end */
    in.scene = 0, in.mode = 1;
    for (unsigned t = 60000; t < 62000; t += 16) n += os_view_second_step(&v, &in, t);
    in.mode = 4;
    for (unsigned t = 62000; t < 64000; t += 16) n += os_view_second_step(&v, &in, t);
    in.mode = 0, in.coop = 0;
    for (unsigned t = 64000; t < 66000; t += 16) n += os_view_second_step(&v, &in, t);
    CHECK(!n);   /* split screen, picture in picture, offline: viewport 1 is the game's */
    in.coop = 1, in.cam = 0, in.shown = 1;
    CHECK(!os_view_second_step(&v, &in, 0) && os_view_second_step(&v, &in, OS_VIEW_SECOND_MS + 1));
}

static void t_view_own(void)
{
    os_view_own_t v = {0};
    os_view_own_in in = {.coop = 1, .who = OS_VIEW_PARTNER, .control = 1};
    CHECK(!os_view_own_step(&v, &in, 1000) && !os_view_own_step(&v, &in, 1000 + OS_VIEW_OWN_MS - 1) && os_view_own_step(&v, &in, 1000 + OS_VIEW_OWN_MS) == 1);
    CHECK(!os_view_own_step(&v, &in, 1016 + OS_VIEW_OWN_MS) && os_view_own_step(&v, &in, 1000 + 2 * OS_VIEW_OWN_MS) == 2);
    in.who = OS_VIEW_MINE;
    CHECK(!os_view_own_step(&v, &in, 9000) && !v.tries);
    /* the event has the character, then a frame of control in the middle of it: nothing */
    in.who = OS_VIEW_SHELF, in.control = 0;
    int n = 0;
    for (unsigned t = 10000; t < 40000; t += 16) in.control = t % 960 == 0, n |= os_view_own_step(&v, &in, t);
    CHECK(!n);
    /* a scene that runs keeps the view, except a left-over one after the shelf */
    in.control = in.scene = 1;
    for (unsigned t = 40000; t < 90000; t += 16) n |= os_view_own_step(&v, &in, t);
    CHECK(!n);
    in.after_shelf = 1;
    CHECK(!os_view_own_step(&v, &in, 90000) && !os_view_own_step(&v, &in, 90000 + OS_VIEW_OWN_SCENE_MS - 1) && os_view_own_step(&v, &in, 90000 + OS_VIEW_OWN_SCENE_MS) == 1);
    /* something puts it back every time: not a call per 400 ms for ever */
    memset(&v, 0, sizeof v), in = (os_view_own_in){.coop = 1, .who = OS_VIEW_PARTNER, .control = 1};
    for (unsigned t = 1000; t < 61000; t += 16) n += os_view_own_step(&v, &in, t) != 0;
    CHECK(n >= 10 && n <= OS_VIEW_OWN_TRIES + 12);
    in.who = OS_VIEW_OTHER, memset(&v, 0, sizeof v), n = 0;
    for (unsigned t = 1000; t < 9000; t += 16) n |= os_view_own_step(&v, &in, t);
    in.who = OS_VIEW_PARTNER, in.coop = 0;
    for (unsigned t = 9000; t < 19000; t += 16) n |= os_view_own_step(&v, &in, t);
    CHECK(!n);
    CHECK(os_view_act_free(0) && os_view_act_free(3) && os_view_act_free(17) && !os_view_act_free(0x80000000u) && !os_view_act_free(128) && !os_view_act_free(226) && !os_view_act_free(230));
}

/* log 2026-12-29 18:29:19: a drawer the partner opened was skipped here */
static void t_drawer(void)
{
    static const unsigned open[2] = {0x1577FE8u, 0x1578050u};
    for (int i = 0; i < 2; i++) {
        for (int a = -1; a <= 8; a++) CHECK(os_act_class_allow(open[i], a) == (a == 1));
        CHECK(!os_drawer_stale(open[i], 0) && os_drawer_stale(open[i], 1) && os_drawer_stale(open[i], 2));   /* open(ing) here already: its item is not given out again */
    }
    CHECK(!os_drawer_stale(0x156CEC0u, 2));
    CHECK(!os_act_class_allow(0x1577FA8u, 1) && !os_act_class_allow(0x1577FC8u, 0) && !os_act_class_allow(0x1577F48u, 2));   /* the player's event, wait, end */
    CHECK(os_drawer_hand(5000, 1, 0, 0, 5100) && os_drawer_hand(5000, 1, 0, 0, 5900));
    CHECK(!os_drawer_hand(5000, 1, 0, 1, 5100) && !os_drawer_hand(5000, 1, 1, 0, 5100) && !os_drawer_hand(5000, 2, 0, 0, 5100) && !os_drawer_hand(5000, 1, -1, 0, 5100));
    CHECK(!os_drawer_hand(0, 1, 0, 0, 100) && !os_drawer_hand(5000, 1, 0, 0, 5000 + OS_DRAWER_HAND_MS));
}

/* playtest 2026-12-30: the valve, the flamethrower and the bladed cage of stage 101 were done by each player alone */
static void t_prison(void)
{
    static const struct { unsigned dti; int act; } k[3] = {{0x1578420u, 2}, {0x156A464u, 4}, {0x1570364u, 1}};
    for (int i = 0; i < 3; i++)
        for (int a = -1; a <= 8; a++) CHECK(os_act_class_allow(k[i].dti, a) == (a == k[i].act));
    CHECK(!os_act_class_allow(0x1578460u, 1) && !os_act_class_allow(0x156A424u, 1) && !os_act_class_allow(0x156A404u, 2) && !os_act_class_allow(0x156A4C4u, 5) && !os_act_class_allow(0x1570344u, 0));
    CHECK(!os_prison_stale(0x1578420u, 0) && os_prison_stale(0x1578420u, 1) && os_prison_stale(0x1578420u, 2));
    CHECK(!os_prison_stale(0x1570364u, 0) && os_prison_stale(0x1570364u, 1));
    CHECK(!os_prison_stale(0x156A464u, 0) && !os_prison_stale(0x156A464u, 2) && os_prison_stale(0x156A464u, 4) && os_prison_stale(0x156A464u, 5) && !os_prison_stale(0x156CEC0u, 4));
    unsigned char b[48];
    for (unsigned lit = 0; lit < 2; lit++) {
        memset(b, 0, sizeof b);
        CHECK(os_flame_enc(b, 16, sizeof b, 0xFFFFFFFDu | (lit << 1)) == OS_SIDE_LEN && os_flame_dec(b, OS_SIDE_LEN) == (int)lit);
        CHECK(os_side_dec(b, OS_SIDE_LEN) == -1);   /* not a door's side */
        CHECK(!os_flame_done((int)lit, lit << 1) && os_flame_done((int)lit, (lit ^ 1u) << 1));
    }
    CHECK(os_flame_enc(b, 48, sizeof b, 2) == 48 && os_flame_enc(b, 16, 32, 2) == 16 && os_flame_dec(b, 16) == -1);
    CHECK(!os_flame_done(-1, 0) && !os_flame_done(-1, 2));
}

/* the side of a door comes from the PC of the player who opens it */
static void t_side(void)
{
    for (unsigned side = 0; side < 2; side++) {
        unsigned char b[48];
        memset(b, 0xEE, sizeof b);
        CHECK(os_side_enc(b, 16, sizeof b, 1, 1, 0xFFFFFFFEu | side) == OS_SIDE_LEN && os_side_dec(b, OS_SIDE_LEN) == (int)side);
        CHECK(b[30] == 0xEE && b[33] == 0xEE);
    }
    unsigned char b[48] = {0};
    CHECK(os_side_enc(b, 16, sizeof b, 0, 1, 1) == 16 && os_side_enc(b, 16, sizeof b, 1, 0, 1) == 16);   /* no opening / its start has not run: unknown, by position */
    CHECK(os_side_enc(b, 48, sizeof b, 1, 1, 1) == 48 && os_side_enc(b, 16, 32, 1, 1, 1) == 16);   /* the handle tail keeps its bytes */
    CHECK(os_side_dec(b, 16) == -1 && os_side_dec(b, 31) == -1 && os_side_dec(b, 33) == -1 && os_side_dec(b, 48) == -1);
    b[31] = 0x53, b[32] = 2;
    CHECK(os_side_dec(b, 33) == -1);
}

static void t_shelf_turn(void)
{
    const os_shelf_turn_in ok = {.area = 100, .coop = 1, .sf206 = 1, .sf237 = 1, .act = 5, .state = 3, .me_moira = 1, .claire_puppet = 1, .zombie = 1};
    os_shelf_turn_in quiet = ok;
    quiet.sf237 = 0;
    int done = 0;
    CHECK(!os_shelf_turn_step(&done, &quiet));
    CHECK(os_shelf_turn_step(&done, &ok) == 1);
    CHECK(!os_shelf_turn_step(&done, &ok));   /* once per scene */
    CHECK(!os_shelf_turn_step(&done, &quiet) && !os_shelf_turn_step(&done, &ok));

    /* SF[237] left on by an earlier attempt never turns the shelf */
    done = 0;
    CHECK(!os_shelf_turn_step(&done, &ok));
    CHECK(!os_shelf_turn_step(&done, &ok));

    /* SF[237] ahead of state 3 stays pending */
    os_shelf_turn_in in = ok;
    done = 1, in.state = 1;
    CHECK(!os_shelf_turn_step(&done, &in));
    CHECK(os_shelf_turn_step(&done, &ok) == 1);
    done = 1, in = ok, in.state = 4;
    CHECK(os_shelf_turn_step(&done, &in) == 1);

    /* every condition denied */
#define DENY(field, value) done = 1, in = ok, in.field = value; CHECK(!os_shelf_turn_step(&done, &in))
    DENY(area, 101);
    DENY(coop, 0);
    DENY(sf206, 0);
    DENY(sf207, 1);
    DENY(sf237, 0);
    DENY(act, 6);
    DENY(act, 1);
    DENY(state, 2);
    DENY(state, -1);
    DENY(me_moira, 0);       /* Claire's PC */
    DENY(claire_puppet, 0);  /* a local Claire: the stock turns by itself */
    DENY(zombie, 0);
#undef DENY

    /* the end of the scene and another area arm it again */
    done = 1;
    CHECK(os_shelf_turn_step(&done, &ok) == 1);
    in = ok, in.sf207 = 1;
    CHECK(!os_shelf_turn_step(&done, &in));
    CHECK(!os_shelf_turn_step(&done, &quiet));
    CHECK(os_shelf_turn_step(&done, &ok) == 1);
    in = ok, in.area = 101;
    CHECK(!os_shelf_turn_step(&done, &in));
    CHECK(!os_shelf_turn_step(&done, &quiet));
    CHECK(os_shelf_turn_step(&done, &ok) == 1);
}

/* kicked doors: log 2026-12-28 19:16:20.883 (100,160,108) 1 -> 5, 19:16:21.918 5 -> 2: the partner saw nothing for 1 s, then an open door */
static void t_kick(void)
{
    const unsigned KICK = 0x156CFA4u, HAND = 0x156CEC0u, WAIT = 0x156CFC4u;
    static const int kicks[3] = {5, 15, 16};
    for (int i = 0; i < 3; i++) {
        int a = os_kick_act(KICK, HAND, kicks[i]);
        CHECK(a == 4 && os_act_class_allow(HAND, a) && os_door_apply(OS_DOOR_BREAK_OP, a, OS_ACT_NONE));
        CHECK(os_kick_act(KICK, 0, kicks[i]) == kicks[i]);      /* no opening by hand in this door's table: skipped as before */
        CHECK(os_kick_act(0, HAND, kicks[i]) == kicks[i]);
        CHECK(!os_act_class_allow(KICK, kicks[i]));             /* the kick itself never runs without its actor */
    }
    CHECK(os_kick_act(HAND, HAND, 4) == 4 && os_kick_act(WAIT, HAND, 2) == 2 && os_kick_act(KICK, HAND, 6) == 6);
    CHECK(os_open_stale(HAND, 4));   /* a kick on a door already open(ing) here does not open it twice */
    /* the open pose does not cut the running opening, and the opening's own end is not sent back */
    CHECK(os_open_running(2, 4, 1000, 2000) && os_open_running(2, 17, 1000, 6900));
    CHECK(!os_open_running(2, 4, 1000, 7100));   /* it hangs: the pose is applied */
    CHECK(!os_open_running(2, 4, 0, 2000));      /* this PC's own opening */
    CHECK(!os_open_running(2, 1, 1000, 2000) && !os_open_running(1, 4, 1000, 2000) && !os_open_running(7, 4, 1000, 2000));
    CHECK(os_open_echo(4, 2, 1000, 3000) && !os_open_echo(4, 2, 0, 3000) && !os_open_echo(1, 2, 1000, 3000) && !os_open_echo(4, 1, 1000, 3000) && !os_open_echo(4, 2, 1000, 9000));
}

/* playtest 2026-12-29: the received transform glides instead of jumping */
static void t_glide(void)
{
    os_glide_t g;
    os_xf_t at = {{0, 0, 0}, {0, 0, 0, 1}}, to = {{100, 0, 50}, {0, 0.70710678f, 0, 0.70710678f}}, out;
    memset(&g, 0, sizeof g);
    CHECK(os_glide_aim(&g, &at, &at, 1000, 0) == 1 && !g.on);   /* the first sample snaps */
    CHECK(os_glide_aim(&g, &at, &to, 1100, 1) == 0 && g.on && g.rest);
    float last = 0.0f;
    for (unsigned t = 1100; t < 1100 + OS_GLIDE_MS; t += 16) {
        CHECK(os_glide_step(&g, t, &out) == 1);
        CHECK(out.p[0] >= last && out.p[0] < 100.0f);   /* monotone, never past the sample */
        last = out.p[0];
    }
    CHECK(os_glide_step(&g, 1100 + OS_GLIDE_MS, &out) == 2 && !g.on);
    CHECK(!memcmp(&out, &to, sizeof to));   /* the end is exact */
    CHECK(os_glide_step(&g, 1300, &out) == 0);
    /* a new target on the way starts from the shown transform */
    os_xf_t next = {{200, 0, 100}, {0, 0.70710678f, 0, 0.70710678f}};
    os_glide_aim(&g, &to, &next, 2000, 0);
    os_glide_step(&g, 2060, &out);
    os_xf_t mid = out, back = {{0, 0, 0}, {0, 0, 0, 1}};
    CHECK(os_glide_aim(&g, &back, &to, 2060, 0) == 0);   /* cur is ignored while gliding */
    os_glide_step(&g, 2060, &out);
    CHECK(out.p[0] == mid.p[0] && out.p[2] == mid.p[2]);
    /* a jump snaps */
    os_xf_t far_ = {{1000, 0, 0}, {0, 0, 0, 1}};
    CHECK(os_glide_aim(&g, &mid, &far_, 2100, 0) == 1 && !g.on);
    /* q and -q are one rotation: the glide does not turn the long way round */
    os_xf_t a = {{0, 0, 0}, {0, 0, 0, 1}}, b = {{10, 0, 0}, {0, 0, 0, -1}};
    os_glide_aim(&g, &a, &b, 3000, 0);
    os_glide_step(&g, 3000 + OS_GLIDE_MS / 2, &out);
    CHECK(out.q[3] > 0.999f);
    CHECK(os_glide_step(&g, 3000 + OS_GLIDE_MS, &out) == 2 && out.q[3] == -1.0f);
}

static void t_skip_log(void)
{
    unsigned lines = 0;
    for (int i = 0; i < 500; i++) lines += (unsigned)os_skip_log(2, 2, lines);   /* the copy got there by itself */
    CHECK(lines == 0);
    CHECK(os_skip_log(0, 2, lines));   /* uSm1793 (101,0,8) stayed at 0 */
    for (int i = 0; i < 500; i++) lines += (unsigned)os_skip_log(0, 2, lines);
    CHECK(lines == OS_SKIP_LINES);
}

int main(void)
{
    t_glide();
    t_kinds();
    t_door_policy();
    t_replay_echo();
    t_coop_plan();
    t_prop_push();
    t_prop_carry();
    t_prop_carry_after_put();
    t_prop_conflict();
    t_prop_wire();
    t_sf();
    t_digest();
    t_levers();
    t_operated();
    t_box_break();
    t_window();
    t_remodel();
    t_door140();
    t_allowlist();
    t_actclass();
    t_kick();
    t_shelf_ambush();
    t_shelf_scene();
    t_shelf_turn();
    t_view_back();
    t_shelf_end();
    t_shelf_after();
    t_view_free();
    t_shelf_zombie();
    t_view_own();
    t_view_second();
    t_drawer();
    t_prison();
    t_side();
    t_skip_log();
#ifdef OS_MODEL_RELEASE020
    printf("objsync (model of release-020): %d checks, %d failed\n", g_checks, g_fail);
#else
    printf("objsync: %d checks, %d failed\n", g_checks, g_fail);
#endif
    return g_fail ? 1 : 0;
}
