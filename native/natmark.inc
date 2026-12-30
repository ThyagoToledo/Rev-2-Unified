/* natmark.inc: Natalia's point lights the enemy's weak point on both PCs (natmark_logic.h). Included from world.inc. Switch: REV2_NATMARK=0. */
#include "natmark_logic.h"
#define NM_LOG "natmark: "
static nm_track g_nm_track;
static int g_nm_on = 1;
static unsigned g_nm_tx, g_nm_rx, g_nm_lost;

static int nm_weak_at(unsigned en, int place, unsigned *obj)
{
    unsigned o = rd32(en + nm_place(place)), vt = o ? rd32(o) : 0;
    int kind = vt > 0x400000 ? nm_kind(rd32(vt + 0x15C)) : NM_NONE;
    if (kind == NM_NONE || !rd32(o + 0xB390)) return NM_NONE;   /* +0xB390: its marker (uWeakPoint) */
    *obj = o;
    return kind;
}

static void natmark_host(const unsigned *list, unsigned n)
{
    if (!g_nm_on) return;
    unsigned now = GetTickCount();
    for (unsigned i = 0; i < n; i++) {
        uint16_t mask = 0;
        float left = 0.0f;
        for (int k = 0; k < NM_PLACES; k++) {
            unsigned o;
            int kind = nm_weak_at(list[i], k, &o);
            if (kind == NM_NONE) continue;
            float s = rdf(o + nm_time_ofs(kind));
            if (nm_due(&g_nm_track, o, s, now)) mask |= (uint16_t)(1u << k), left = s;
        }
        layout_t l;
        if (!mask || !layout_of(list[i], &l)) continue;
        uint8_t m[NM_MSG_LEN];
        nm_pack(m, l.a, (uint16_t)l.b, (uint16_t)l.c, mask);
        w_ev_send(EV_W_NATMARK, m, NM_MSG_LEN);
        if (g_nm_tx++ < 40) r2_log(NM_LOG "weak point of (%d,%u,%u) marked here, places %04x, %.1f s left: sent", l.a, l.b, l.c, mask, left);
    }
}

static void natmark_event(const cp_event *e)
{
    int32_t a;
    uint16_t b, c, mask;
    if (!g_nm_on || cs_is_host(g_cs) || !nm_unpack(e->body, e->len, &a, &b, &c, &mask)) return;
    unsigned en = w_find_active(SENEMY_CELL, a, b, c), done = 0;
    for (int k = 0; en && k < NM_PLACES; k++) {
        unsigned o;
        int kind = mask & (1u << k) ? nm_weak_at(en, k, &o) : NM_NONE;
        if (kind == NM_NONE) continue;
        unsigned f = rd32(o + nm_flag_ofs(kind)) | nm_flag_bit(kind);
        if (wr(o + nm_flag_ofs(kind), &f, 4)) done |= 1u << k;
    }
    if (!done) g_nm_lost++;
    if (g_nm_rx++ < 40) r2_log(NM_LOG "weak point of (%d,%u,%u) marked by the host, places %04x: enemy %08x, shown %04x", a, b, c, mask, en, done);
}
