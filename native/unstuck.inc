/* unstuck.inc: the "free my character" key (both players, each PC frees only its own human). Included from coop3.c after downed.inc; logic and tests: unstuck_logic.h.
 *
 *   hold 1 s  the game's own ChangeAction on the local human: 0 (idle), or 0xB9 (the stock end of a grab) out of a hold without a living holder
 *   hold 3 s  also moves it to the partner with the game's own teleport (stuck in the geometry)
 *   then      one event (CP_EV_USER + 0x74): the partner's PC takes its puppet of this human out of a scripted action and follows the new place at once
 * The walk lock (PlayerAttr type 9) is switched off only by the game's own function, by itself or with the key, never by writing its bit.
 * No set model or scene state is written: no native call is known that ends a stuck sequence. */
#include "unstuck_logic.h"
#define US_LOG "unstuck: "

enum { EV_US = 0x174 };   /* CP_EV_USER + 0x74 UNSTUCK (docs\protocol.md): u8 level (1 idle, 2 moved) */

static us_hold g_us_hold;
static int g_us_armed;   /* level 1 of this press was accepted */
static us_walk_lock g_us_walk;
static unsigned g_us_walk_n;
static uint32_t g_us_use_t, g_us_act_t;
static unsigned g_us_act_prev, g_us_n, g_us_moved, g_us_refused, g_us_rx;

static int us_partner_sample(cp_state *o)
{
    memset(o, 0, sizeof *o);
    return g_cs && g_rem_pid >= 0 && cs_remote_sample(g_cs, g_rem_pid, cs_now(g_cs) + 5000, o) != CS_SAMPLE_NONE;   /* a time far ahead: the newest sample */
}

static int us_holder_alive(unsigned p)
{
    glue_hold_in_t in;
    unsigned hact = 0;
    char cls[64];
    memset(&in, 0, sizeof in);
    w_holder_info(rd32(p + 0x3788), &in, &hact, cls, sizeof cls);
    return in.holder_found && in.holder_hp > 0;
}

static void us_facts_get(unsigned p, int slot, uint32_t act_t, uint32_t use_t, int net, uint32_t now, us_facts *f)
{
    unsigned act = rd32(p + 0x1A54);
    cp_state o;
    int seq, sm_act;
    memset(f, 0, sizeof *f);
    f->dead = (int)rd32(p + 0x1A08) <= 0 || dl_dead_reasons(p) != 0 || dl_is_down_act(act) || (net && g_dl_on && g_dl_ready && dl_state(&g_dl, slot) != DL_ALIVE);
    f->held = glue_is_held(act, rd32(p + 0x7900));
    f->holder_alive = f->held && us_holder_alive(p);
    f->scripted = act == 0x80000000u;
    f->scripted_ms = now - act_t;
    sc_watched_state(&seq, &sm_act);
    f->scene = w_demo_running() || sc_playing(0xFFFFFFFFu) || (net && sc_sf_hold(seq, sm_act));
    f->partner_playing = net && us_partner_sample(&o) && !(o.flags & (CP_SF_CUTSCENE | CP_SF_LOADING));
    f->used = use_t != 0;
    f->since_use_ms = now - use_t;
}

static void us_change_action(unsigned p, unsigned id, unsigned arg2, unsigned arg5)
{
    unsigned vt = rd32(p), fn = rd32(vt + 0xB8);
    if (fn > 0x400000 && fn < 0x1400000) {
        unsigned args[6] = {p, id, arg2, 0, 0xFFFFFFFFu, arg5};
        do_call(2, fn, args, 6);
    }
}

static void us_stop_overlay_layers(unsigned p)
{
    unsigned nl = rd32(p + 0x494);
    if (nl > PM_LAYERS) nl = PM_LAYERS;
    for (unsigned l = 2; l < nl; l++)
        if (pm_rd16(pm_rec(p, l) + 4) != PM_NO_ID) pm_stop(p, l);
}

/* the call the scripts make: PlayerAttr type 9, off (stdcall, 2 args; +4 = player index, +5 = type, +6 = on; 1 = no such player) */
static void us_walk_unlock(unsigned p, int slot, const char *why)
{
    unsigned char attr[16] = {0};
    attr[4] = (unsigned char)slot, attr[5] = 9, attr[6] = 0;
    unsigned args[2] = {(unsigned)attr, 0}, before = rd32(p + 0x7900);
    unsigned r = do_call(1, 0x875270, args, 2);
    if (g_us_walk_n++ < 30)
        r2_log(US_LOG "walk lock off (%s): area %u, slot %d, flags7900 %08x -> %08x, result %u", why, story_area_id(), slot, before, rd32(p + 0x7900), r);
}

static void us_idle(unsigned p, int holder_alive, int slot, int net)
{
    int held = glue_is_held(rd32(p + 0x1A54), rd32(p + 0x7900));
    if (rd32(p + 0x7900) & US_WALK_BIT) us_walk_unlock(p, slot, "key");
    /* arg5=1 matches cEm1100ActGrapPL grab release (0xB9); arg2=1 forces idle reset even when already in action 0 */
    if (held) us_change_action(p, 0xB9u, 0u, 1u);
    else us_change_action(p, 0u, 1u, 0u);
    us_stop_overlay_layers(p);
    /* restore body controller bit (cleared by pmot or cancelled scripted actions) */
    unsigned ctrl = rd32(p + 0x78E8);
    if (!(ctrl & 0x8u)) {
        ctrl |= 0x8u;
        wr(p + 0x78E8, &ctrl, 4);
    }
    unsigned z = 0;
    if (held && !holder_alive) {
        unsigned f79 = rd32(p + 0x7900) & ~GLUE_HOLD_FLAG;
        wr(p + 0x7900, &f79, 4);
        wr(p + 0x3788, &z, 4);
    }
    /* clear stale set-model coop latch (+0x3785 is a single busy byte) and rescue pointers */
    unsigned char zb = 0;
    wr(p + 0x3785, &zb, 1);
    wr(p + 0x6F60, &z, 4);
    wr(p + 0x7BD8, &z, 4);
    wr(p + 0x7BE8, &z, 4);
    wr(p + 0x7BEC, &z, 4);
    if (!net) return;   /* offline the seats and the view mode are the game's (split screen) */
    padseat_apply("unstuck");
    unsigned gm = rd32(0x157AE00);
    if (gm && rd32(gm + 0x8F4) != 0 && !w_demo_running() && !sc_playing(0xFFFFFFFFu)) wr(gm + 0x8F4, &z, 4);
}

/* to the partner's newest place; only on the same floor stage (another stage's blocks may not be loaded here) */
static int us_move_to_partner(unsigned p)
{
    cp_state o;
    unsigned q = player_obj(g_rem_slot);
    if (!q || q == p || rd32(q + 0x3F54) != story_area_id() || !us_partner_sample(&o) || (o.flags & (CP_SF_DEAD | CP_SF_DOWN | CP_SF_LOADING | CP_SF_CUTSCENE))) return 0;
    float x = o.pos[0], y = o.pos[1], z = o.pos[2], yaw = o.yaw;
    wr(p + 0x39A0, &x, 4), wr(p + 0x39A4, &y, 4), wr(p + 0x39A8, &z, 4), wr(p + 0x39C4, &yaw, 4);
    unsigned a1[1] = {p};
    do_call(3, 0x710FD0, a1, 1);   /* the game's own teleport: target fields -> body */
    return 1;
}

static void us_strip(int kind, unsigned left_s)
{
    char n[16];
    snprintf(n, sizeof n, "%u", left_s);
    menu_banner(kind, n, 3000);
}

static void us_run(unsigned p, uint32_t now, int level)
{
    if (level == 2 && !g_us_armed) return;
    us_facts f;
    us_facts_get(p, g_my_slot, g_us_act_t, g_us_use_t, 1, now, &f);
    if (level == 2) f.used = 0;   /* the same press: no cooldown against itself */
    int r = us_decide(&f);
    unsigned act = rd32(p + 0x1A54);
    if (r != US_OK) {
        static const int strip[] = {0, MB_US_DEAD, MB_US_GRAB, MB_US_SCENE, MB_US_BUSY, MB_US_WAIT};
        g_us_armed = 0;
        if (++g_us_refused < 60) {
            int seq, sm_act;
            const char *key = sc_watched_state(&seq, &sm_act);
            r2_log(US_LOG "refused (%d: 1 dead / down, 2 grabbed, 3 scene, 4 busy, 5 too soon): action %u for %u ms, flags7900 %08x, demo %d, scene slot %d, watched scene '%s' state %d action %d, partner playing %d",
                   r, act, f.scripted_ms, rd32(p + 0x7900), w_demo_running(), sc_playing(0xFFFFFFFFu), key, seq, sm_act, f.partner_playing);
        }
        us_strip(strip[r], r == US_WAIT ? (US_COOLDOWN_MS - f.since_use_ms + 999) / 1000 : 0);
        return;
    }
    if (level == 2) {
        if (!us_move_to_partner(p)) {
            us_strip(MB_US_NOPARTNER, 0);
            return;
        }
        g_us_moved++;
    } else
        us_idle(p, f.holder_alive, g_my_slot, 1), g_us_armed = 1, g_us_n++;
    g_us_use_t = now ? now : 1;
    w_view_recenter("asks with the free key");
    r2_log(US_LOG "level %d: action %u -> %u, pstate %08x ctrl %08x flags7900 %08x at (%.0f,%.0f,%.0f)", level, act, rd32(p + 0x1A54), rd32(p + 0x37B8), rd32(p + 0x78E8), rd32(p + 0x7900),
           rdf(p + 0x40), rdf(p + 0x44), rdf(p + 0x48));
    us_strip(level == 2 ? MB_US_MOVED : MB_US_DONE, 0);
    unsigned char b[1] = {(unsigned char)level};
    cs_send_event(g_cs, EV_US, b, 1);
}

/* coop_game.inc, every frame of a session */
static void us_frame(void)
{
    unsigned p = player_obj(g_my_slot);
    uint32_t now = GetTickCount();
    if (!p || g_state != G_RUN || !game_in_episode() || game_paused()) {
        us_hold_step(&g_us_hold, 0, now);
        g_us_act_t = now;
        g_us_walk.running = 0;
        return;
    }
    unsigned area = story_area_id();
    int locked = (rd32(p + 0x7900) & US_WALK_BIT) != 0;
    int marker = locked && area == US_WALK_AREA && (scen_get(129) || scen_get(196) || scen_get(219));
    if (us_walk_lock_step(&g_us_walk, area, locked, marker, now)) us_walk_unlock(p, g_my_slot, "the script's voice line never ended");
    unsigned act = rd32(p + 0x1A54);
    if (act != g_us_act_prev) g_us_act_prev = act, g_us_act_t = now;
    int level = us_hold_step(&g_us_hold, menu_unstuck_input(), now);
    if (level) us_run(p, now, level);
}

/* coop_game.inc, every frame without a session: only the key, level 1, for each human of this PC (never the AI partner) */
static void us_solo_frame(void)
{
    static struct { us_hold hold; unsigned act_prev; uint32_t act_t, use_t; } st[2];
    uint32_t now = GetTickCount();
    unsigned gm = rd32(0x157AE00), raid[2] = {gm, 0xFFFFFFFFu};
    int on = !(g_cs && cs_active(g_cs)) && gm && game_in_episode() && !game_paused() && !(do_call(2, 0x887910, raid, 2) & 0xFF);
    unsigned p[2] = {on ? player_obj(0) : 0, on ? player_obj(1) : 0};
    int two = p[0] && p[1] && !(rd32(p[0] + 0x7920) & 0xFF) && !(rd32(p[1] + 0x7920) & 0xFF);
    for (int s = 0; s < 2; s++) {
        if (!p[s] || (rd32(p[s] + 0x7920) & 0xFF)) {
            us_hold_step(&st[s].hold, 0, now);
            st[s].act_t = now;
            continue;
        }
        unsigned act = rd32(p[s] + 0x1A54);
        unsigned short pb = 0;
        if (act != st[s].act_prev) st[s].act_prev = act, st[s].act_t = now;
        int down = (mg_keyboard_ok(two, rd32(p[s] + 0x7924)) && menu_unstuck_key_down()) || (local_pad(p[s], two, &pb) && menu_unstuck_pad_down(pb));
        int level = us_hold_step(&st[s].hold, down, now);
        if (!us_solo_level(0, rd32(p[s] + 0x7920), level)) continue;
        us_facts f;
        us_facts_get(p[s], s, st[s].act_t, st[s].use_t, 0, now, &f);
        int r = us_decide(&f);
        r2_log(US_LOG "offline key, slot %d: %s (%d), action %u", s, r == US_OK ? "freed" : "refused", r, act);
        if (r != US_OK) {
            static const int strip[] = {0, MB_US_DEAD, MB_US_GRAB, MB_US_SCENE, MB_US_BUSY, MB_US_WAIT};
            us_strip(strip[r], r == US_WAIT ? (US_COOLDOWN_MS - f.since_use_ms + 999) / 1000 : 0);
            continue;
        }
        us_idle(p[s], f.holder_alive, s, 0);
        st[s].use_t = now ? now : 1;
        us_strip(MB_US_DONE, 0);
    }
}

/* the partner freed its human: the puppet of it here follows at once */
static void us_on_event(const cp_event *e)
{
    unsigned p = player_obj(g_rem_slot);
    if (e->len < 1 || g_state != G_RUN || !p || p == player_obj(g_my_slot)) return;
    pa_guard_reset(&g_pa);
    g_pup_script_since = g_pup_held_last = 0, g_pup_have = 0;   /* the next sample teleports the puppet and picks its action anew */
    unsigned act = rd32(p + 0x1A54), held = (rd32(p + 0x7900) & GLUE_HOLD_FLAG) != 0;   /* held by an enemy HERE: left to the grab */
    if (act == 0x80000000u && !held) us_change_action(p, 0u, 1u, 0u);
    g_us_rx++;
    r2_log(US_LOG "the partner freed its character (level %u): my puppet of it was in action %u%s", e->body[0], act, held ? " (held here: kept)" : "");
}
