/* stride.inc: feeds the owner's stride to the puppet through the engine's own channel for remote players (stride_logic.h says why). Included from coop_game.inc.
 * Switch: `net stride [0|1]`, REV2_STRIDE=0. */
#include "stride_logic.h"
#define SD_FRESH_MS 300u

static int g_sd_on = -1;
static unsigned g_sd_t, g_sd_writes, g_sd_norec, g_sd_dash_frames;

static int sd_enabled(void)
{
    char v[8];
    if (g_sd_on < 0) g_sd_on = !(r2_env("REV2_STRIDE", v, sizeof v) && v[0] == '0');
    return g_sd_on;
}

/* the network record of a remote player, 0 unless the record names this very player */
static unsigned sd_record(unsigned p)
{
    unsigned mgr = rd32(0x1567EAC), idx = p ? rd32(p + 0x790C) & 0xFFu : 0xFFu;
    if (!mgr || idx >= 8 || rd32(p + 0x7920) != 2) return 0;
    unsigned rec = mgr + 0x1810 + idx * 0x110;
    return rd32(rec + 0x54) == p ? rec : 0;
}

static void sd_write(unsigned p, uint32_t action, uint8_t net, float blend, int blocked)
{
    unsigned rec = sd_record(p);
    if (!rec) {
        g_sd_norec++;
        return;
    }
    uint8_t cur = (uint8_t)rd32(rec + 0x66), next = sd_next(cur, action, net, blend, blocked || !sd_enabled(), (rd32(p + 0x78E8) & SD_CTRL_AIM) != 0);
    if (next != cur) wr(rec + 0x66, &next, 1), g_sd_writes++;
}

static void sd_apply(unsigned p, const cp_state *o, float blend, int blocked)
{
    g_sd_t = GetTickCount();
    if (sd_enabled()) {
        float base = (float)o->elev / 100.0f, cur = rdf(p + 0x7958), dir = sd_next_dir(cur, o->aim, base);
        wr(p + 0x7954, &base, 4), wr(p + 0x7958, &dir, 4);
    }
    sd_write(p, o->action, o->stride, blend, blocked);
    unsigned main = rd32(0x15DE6F8);
    if (sd_enabled() && !blocked && main && sd_record(p)) {   /* the engine's frame time, the value its own counter adds (0x7245E8) */
        float t = rdf(p + 0x7A48), n = sd_next_dash_t(t, rd32(p + 0x7A38), rd32(p + 0x7A3C), o->stride, rd32(p + 0x78F8), rdf(main + 0x2838C));
        if (n != t) wr(p + 0x7A48, &n, 4), g_sd_dash_frames++;
    }
}

/* the puppet is not driven any more (its owner is in a cutscene, loading, dead or silent): it must not keep walking on the spot */
static void sd_expire(unsigned p)
{
    if (g_sd_t && GetTickCount() - g_sd_t > SD_FRESH_MS) g_sd_t = 0, sd_write(p, 0, 0, 0.0f, 1);
}

static void sd_describe(unsigned p, char *out, size_t size)
{
    unsigned rec = sd_record(p);
    snprintf(out, size, "stride rec %u state %u class %u dash %.2f dir %.0f yaw %.0f motion %u/%u", rec ? rd32(rec + 0x66) & 0xFFu : 999u, p ? rd32(p + 0x7A38) : 0, p ? rd32(p + 0x7A3C) : 0, p ? (double)rdf(p + 0x7A48) : 0.0, p ? (double)rdf(p + 0x7958) : 0.0,
             p ? (double)(player_yaw(p) * 57.29578f) : 0.0, p ? rd32(p + 0x4A4) & 0xFFFFu : 0,
             p ? rd32(p + 0x5E4) & 0xFFFFu : 0);
}

static void sd_command(unsigned p, const char *rest, char *out, size_t size)
{
    char d[128];
    if (rest && rest[0]) g_sd_on = atoi(rest) != 0;
    sd_describe(p, d, sizeof d);
    snprintf(out, size, "stride: %s; %s; writes %u, no record %u, dash frames %u", sd_enabled() ? "on" : "off", d, g_sd_writes, g_sd_norec, g_sd_dash_frames);
}
