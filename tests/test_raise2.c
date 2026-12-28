/*
 * 0.3.7 offline test of native/raise2_logic.h: the cabinet hand-over (public issue #4, item 5). A model of two PCs (host = Claire, guest = Moira) runs the two-phase cabinet:
 * the second press is made by Moira's human on the guest only, and the host's leader waits in state 4 until the press arrives. With the 0.3.6 model (nothing sent) the host never
 * leaves state 4 (the test fails under -DR2R_MODEL_BEFORE_037).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../native/raise2_logic.h"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

typedef struct { int act, st, mode, pressed; } pc_t;   /* the sm of one PC */

/* one PC runs the stock press for `slot` (a local press: replay = 0, or the replayed press: replay = 1). Returns 1 when a net event has to be sent */
static int press(pc_t *p, int replay, int slot, int my_slot)
{
    int before = p->mode;
    if (p->act == R2R_ACT_RAISE && p->st == R2R_STATE_WAIT && !p->mode) { p->mode = 1; p->pressed = 1; p->st = 5; }   /* FUN_007FD550 + the state machine moving on */
    return r2r_send(replay, slot, my_slot, before, p->mode);
}

static void test_sender(void)
{
    CHECK(r2r_send(0, 1, 1, 0, 1) == 1);          /* the guest's own human presses: sent */
    CHECK(r2r_send(1, 1, 1, 0, 1) == 0);          /* the replay of the partner's press is never sent back (echo) */
    CHECK(r2r_send(0, 0, 1, 0, 1) == 0);          /* the press is for the other player's slot: not ours to send */
    CHECK(r2r_send(0, 1, 1, 1, 1) == 0);          /* the press did not take effect (already swapped): nothing to mirror */
    CHECK(r2r_send(0, 1, 1, 0, 0) == 0);          /* the stock callback refused */
    CHECK(r2r_send(0, 2, 2, 0, 1) == 0);          /* slots 0 and 1 only */
    CHECK(r2r_send(0, -1, -1, 0, 1) == 0);
}

static void test_plan(void)
{
    CHECK(r2r_plan(3, 4, 0, 0, 0) == R2R_APPLY);
    CHECK(r2r_plan(3, 2, 0, 0, 100) == R2R_WAIT);       /* the host's own phase 1 is still running */
    CHECK(r2r_plan(1, 0, 0, 0, 100) == R2R_WAIT);
    CHECK(r2r_plan(3, 2, 0, 0, 20000) == R2R_DROP);     /* never got there */
    CHECK(r2r_plan(3, 4, 1, 0, 0) == R2R_DROP);         /* already swapped here */
    CHECK(r2r_plan(3, 4, 0, 1, 0) == R2R_DROP);         /* already pressed here */
    CHECK(r2r_plan(0, 0, 0, 0, 20000) == R2R_DROP);
}

/* two PCs, the press on the guest, the event delivered after `delay_ms` of the host's phase 1 */
static int scenario(int delay_ms, int host_state_when_arrives)
{
    pc_t host = {3, host_state_when_arrives, 0, 0}, guest = {3, 4, 0, 0};
    int send = press(&guest, 0, 1, 1);
    unsigned age = 0;
    if (!send) return 0;
    for (;;) {                                           /* the host's tick: 100 ms steps, phase 1 ends after delay_ms */
        int plan = r2r_plan(host.act, host.st, host.mode, host.pressed, age);
        if (plan == R2R_APPLY) { press(&host, 1, 1, 0); break; }
        if (plan == R2R_DROP) break;
        age += 100;
        if ((int)age >= delay_ms) host.st = 4;
    }
    return host.mode == 1 && guest.mode == 1;
}

static void test_two_pcs(void)
{
    CHECK(scenario(0, 4) == 1);          /* the host is already waiting */
    CHECK(scenario(1500, 2) == 1);       /* the host is still in phase 1: waits, then applies */
    CHECK(scenario(30000, 2) == 0);      /* the host never gets there: dropped, no hang */
    /* the host's own human pressing too (both press nearly together): the second one is dropped */
    {
        pc_t host = {3, 4, 0, 0};
        press(&host, 0, 1, 0);
        CHECK(r2r_plan(host.act, host.st, host.mode, host.pressed, 0) == R2R_DROP);
    }
}

/* the third press: Claire is through and lets Moira go on HER PC; Moira's PC has to follow (playtest 2026-12-28: it never did) */
static int let_go(int st, int mode, unsigned through_ms, int press_arrives)
{
    pc_t moira = {R2R_ACT_RAISE, st, mode, 0};
    unsigned hold = 0;
    for (unsigned t = 0; t <= 30000; t += 100) {
        if (moira.st == R2R_STATE_THROUGH && t >= through_ms) moira.st = R2R_STATE_HOLD;
        if (press_arrives) {
            int plan = r2r_end_plan(moira.act, moira.st, moira.mode, t);
            if (plan == R2R_APPLY) return (int)t;
            if (plan == R2R_DROP) press_arrives = 0;
        }
        hold = moira.st == R2R_STATE_HOLD ? hold + 100 : 0;
        if (r2r_release_due(moira.act, moira.st, moira.mode, 1, hold)) return (int)t;
    }
    return -1;
}

static void test_third_press(void)
{
    CHECK(let_go(R2R_STATE_HOLD, 1, 0, 1) == 0);                              /* already holding: at once */
    CHECK(let_go(R2R_STATE_THROUGH, 1, 1500, 1) == 1500);                     /* the puppet is still squatting through here */
    CHECK(let_go(R2R_STATE_THROUGH, 1, 60000, 1) == (int)R2R_THROUGH_MS);     /* its squat was cut short: not for ever */
    int t = let_go(R2R_STATE_HOLD, 1, 0, 0);
    CHECK(t >= (int)R2R_RELEASE_MS - 100 && t <= (int)R2R_RELEASE_MS);        /* no press ever comes: the way out */
    /* roles not swapped: the callback would make the second press */
    CHECK(r2r_end_plan(3, 4, 0, 0) == R2R_WAIT);
    CHECK(r2r_end_plan(3, 3, 0, 5000) == R2R_WAIT);
    CHECK(r2r_end_plan(3, 4, 0, 20000) == R2R_DROP);
    /* the raise motion itself still runs (state 4 with the roles swapped) */
    CHECK(r2r_end_plan(3, 4, 1, 5000) == R2R_WAIT);
    /* let go already: a second one does nothing */
    CHECK(r2r_end_plan(5, 0, 1, 0) == R2R_DROP && r2r_end_plan(6, 0, 1, 0) == R2R_DROP);
    /* never released early, during phases 1 / 2, or when the human is free */
    CHECK(!r2r_release_due(3, 3, 1, 1, R2R_RELEASE_MS - 1));
    CHECK(!r2r_release_due(3, 3, 0, 1, 60000));
    CHECK(!r2r_release_due(3, 4, 0, 1, 60000) && !r2r_release_due(3, 5, 1, 1, 60000));
    CHECK(!r2r_release_due(3, 3, 1, 0, 60000) && !r2r_release_due(5, 3, 1, 1, 60000));
}

int main(void)
{
    test_third_press();
    test_sender();
    test_plan();
    test_two_pcs();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
