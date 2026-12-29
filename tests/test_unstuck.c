/* test_unstuck.c: the "free my character" key (native/unstuck_logic.h). Built with -DUS_MODEL_NO_REFUSAL (a rule that never refuses) it must FAIL (tests/build.sh). */
#include <stdio.h>
#include "../native/unstuck_logic.h"

static int bad, n;
#define CHECK(c, ...) do { n++; if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void settings(void)
{
    char s[64];
    CHECK(us_key_parse("") == US_DEFAULT_VK && us_key_parse(NULL) == US_DEFAULT_VK && US_DEFAULT_VK == us_key_parse("F8"), "default F8");
    CHECK(us_key_parse("f1") == 0x70 && us_key_parse("F12") == 0x7B && us_key_parse("h") == 'H' && us_key_parse("5") == '5', "F keys, letters, digits");
    CHECK(!us_key_parse("off") && !us_key_parse("0"), "off");
    CHECK(us_key_parse("F13") == US_DEFAULT_VK && us_key_parse("enter") == US_DEFAULT_VK, "unknown names fall back to the default");
    us_key_name(US_DEFAULT_VK, s, sizeof s);
    CHECK(!strcmp(s, "F8"), "key name '%s'", s);
    CHECK(us_pad_parse("") == 0x380u && us_pad_parse("0x0120") == 0x120u && us_pad_parse("0") == 0 && us_pad_parse("zz") == 0x380u && us_pad_parse("0x10000") == 0x380u, "pad mask");
    us_pad_name(0x380, s, sizeof s);
    CHECK(!strcmp(s, "LB+RB+R3"), "pad name '%s'", s);
    CHECK(us_pad_down(0x1380, 0x380) && !us_pad_down(0x300, 0x380) && !us_pad_down(0xFFFF, 0), "the whole chord; 0 = no pad key");
    CHECK((US_DEFAULT_PAD & 0x00C0u) != 0x00C0u, "the default chord is not the partner gate's call");
}

static void hold(void)
{
    us_hold h = {0};
    CHECK(!us_hold_step(&h, 1, 100) && !us_hold_step(&h, 1, 100 + 999), "999 ms: nothing");
    CHECK(us_hold_step(&h, 1, 1100) == 1 && !us_hold_step(&h, 1, 1200), "level 1 once");
    CHECK(us_hold_step(&h, 1, 3100) == 2 && !us_hold_step(&h, 1, 9000), "level 2 once");
    CHECK(!us_hold_step(&h, 0, 9100) && !us_hold_step(&h, 1, 9200) && us_hold_step(&h, 1, 10200) == 1, "a new press starts again");
    us_hold w = {0};
    us_hold_step(&w, 1, 0xFFFFFF00u);
    CHECK(us_hold_step(&w, 1, 0xFFFFFF00u + 1000u) == 1, "the tick count wraps");
}

static void refusals(void)
{
    us_facts f = {0};
    CHECK(us_decide(&f) == US_OK, "idle and stuck in the geometry: allowed");
    f.dead = 1;
    CHECK(us_decide(&f) == US_DEAD, "dead or downed");
    f = (us_facts){.held = 1, .holder_alive = 1, .scripted = 1, .scripted_ms = 90000, .partner_playing = 1};
    CHECK(us_decide(&f) == US_GRAB, "a living enemy holds: never, however long");
    f.holder_alive = 0;
    CHECK(us_decide(&f) == US_OK, "a hold without a living holder");
    CHECK(US_STUCK_SCENE_MS == 12000u, "stuck scene threshold lowered to 12 s");
    f = (us_facts){.scene = 1};
    CHECK(us_decide(&f) == US_SCENE, "a running scene");
    f = (us_facts){.scene = 1, .scripted = 1, .scripted_ms = 11999, .partner_playing = 1};
    CHECK(us_decide(&f) == US_SCENE, "11999 ms: still a scene");
    f.scripted_ms = 12000;
    CHECK(us_decide(&f) == US_OK, "stuck for 12 s while the partner plays");
    f.partner_playing = 0;
    CHECK(us_decide(&f) == US_SCENE, "the partner is in the scene too: not stuck");
    /* uSm1871 sDemo slot 4 trap: held with no living holder while scene + scripted are set */
    f = (us_facts){.held = 1, .holder_alive = 0, .scene = 1, .scripted = 1, .scripted_ms = 500, .partner_playing = 0};
    CHECK(us_decide(&f) == US_OK, "orphaned hold breaks out even during scene and under scripted min");
    f.holder_alive = 1;
    CHECK(us_decide(&f) == US_GRAB, "living enemy grab still refused during scene");
    f = (us_facts){.held = 1, .holder_alive = 0, .scene = 1, .dead = 1};
    CHECK(us_decide(&f) == US_DEAD, "orphaned hold still refused when dead or downed");
    f = (us_facts){.held = 1, .holder_alive = 0, .scene = 1, .used = 1, .since_use_ms = 1000};
    CHECK(us_decide(&f) == US_WAIT, "orphaned hold still respects cooldown");
    f = (us_facts){.scripted = 1, .scripted_ms = 4999};
    CHECK(us_decide(&f) == US_BUSY, "a short scripted action (door, lever) is not cut");
    f.scripted_ms = 5000;
    CHECK(us_decide(&f) == US_OK, "5 s in a scripted action without a scene");
    f = (us_facts){.used = 1, .since_use_ms = 9999};
    CHECK(us_decide(&f) == US_WAIT, "10 s between two uses");
    f.since_use_ms = 10000;
    CHECK(us_decide(&f) == US_OK, "after the cooldown");
}

static void walk_lock(void)
{
    us_walk_lock w = {0};
    CHECK(!us_walk_lock_step(&w, 100, 1, 1, 1000) && !us_walk_lock_step(&w, 100, 1, 1, 3999), "2999 ms: wait");
    CHECK(us_walk_lock_step(&w, 100, 1, 1, 4000) == 1, "3 s locked past the markers: unlock");
    CHECK(!us_walk_lock_step(&w, 100, 1, 1, 4001) && !us_walk_lock_step(&w, 100, 1, 1, 6999), "no second try before 3 more seconds");
    CHECK(us_walk_lock_step(&w, 100, 1, 1, 7000) == 1, "still locked: try again");
    static const struct { unsigned area; int locked, marker; const char *what; } drop[] = {{101, 1, 1, "another area"}, {100, 0, 1, "the bit went off"}, {100, 1, 0, "no marker"}};
    for (unsigned i = 0; i < 3; i++) {
        w = (us_walk_lock){0};
        us_walk_lock_step(&w, 100, 1, 1, 1000);
        CHECK(!us_walk_lock_step(&w, drop[i].area, drop[i].locked, drop[i].marker, 3000), "%s: never fires", drop[i].what);
        CHECK(!us_walk_lock_step(&w, 100, 1, 1, 4000) && !us_walk_lock_step(&w, 100, 1, 1, 6999), "%s: the clock starts again", drop[i].what);
    }
    w = (us_walk_lock){0};
    CHECK(!us_walk_lock_step(&w, 100, 1, 1, 0xFFFFFC18u) && !us_walk_lock_step(&w, 100, 1, 1, 1999u), "tick wrap: 2999 ms");
    CHECK(us_walk_lock_step(&w, 100, 1, 1, 2000u) == 1, "tick wrap: 3000 ms");
}

static void solo(void)
{
    CHECK(us_solo_level(0, 0, 1), "offline: the key frees the human of this PC");
    CHECK(!us_solo_level(0, 1, 1) && !us_solo_level(0, 2, 1), "never the AI partner or a puppet");
    CHECK(!us_solo_level(0, 0, 2) && !us_solo_level(0, 0, 0), "no move to the partner offline");
    CHECK(!us_solo_level(1, 0, 1), "a session keeps its own path");
}

int main(void)
{
    settings();
    hold();
    refusals();
    walk_lock();
    solo();
    printf("unstuck: %d checks, %d failed\n", n, bad);
    return bad != 0;
}
