/* coopsave_copies_logic.h: the pure rules of the earlier copies of the co-op save (coopsave_copies.inc), checked by tests/test_coopsave_copies.c.
 * A copy is "<account hash>_<number>_ep<n>-half<h>.dat" and, when the pair was coherent, the same name with .rec. ep 5 = The Struggle, 9 = Little Miss, 0 = unknown. */
#ifndef COOPSAVE_COPIES_LOGIC_H
#define COOPSAVE_COPIES_LOGIC_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "coopsave_logic.h"

#define CPK_FOLDER "rev2_coop_copies"
#define CPK_KEEP_RECENT 5
#define CPK_NAME_MAX 64

typedef struct {
    unsigned seq, group;
    int has_dat, has_rec, keep;
} cpk_copy;

/* episode and half of a checkpoint; not cps_save_key: a save the lobby cannot continue still belongs to its episode */
static inline unsigned cpk_group(const cps_rec *r)
{
    if (!r || !cps_rec_valid(r)) return 0;
    int st = (int)cps_rec_field(r, CPS_S_STAGE);
    int room = cps_room_episode(st, (int)cps_rec_field(r, CPS_S_EPISODE)), part = cps_stage_part(st);
    return room > 0 && part >= 0 ? (unsigned)(room * 2 + part) : 0u;
}
static inline void cpk_name(char *out, size_t size, uint32_t hash, unsigned seq, unsigned group, int rec)
{
    snprintf(out, size, "%08x_%06u_ep%u-half%u.%s", (unsigned)hash, seq, group / 2, group % 2 + 1, rec ? "rec" : "dat");
}
/* 1 only for a name cpk_name would write: a file the player renamed or added is never counted or deleted */
static inline int cpk_parse(const char *name, uint32_t hash, unsigned *seq, unsigned *group, int *rec)
{
    unsigned h = 0, s = 0, ep = 0, half = 0;
    char ext[4] = {0}, again[CPK_NAME_MAX];
    if (sscanf(name, "%8x_%u_ep%u-half%u.%3s", &h, &s, &ep, &half, ext) != 5 || h != hash || !s || half < 1 || half > 2) return 0;
    int is_rec = !strcmp(ext, "rec");
    cpk_name(again, sizeof again, hash, s, ep * 2 + half - 1, is_rec);
    if (strcmp(again, name)) return 0;
    *seq = s, *group = ep * 2 + half - 1, *rec = is_rec;
    return 1;
}
/* .rec is written after .dat in the same save call; an older .rec means that step was lost and it describes a previous save */
static inline int cpk_pair_coherent(int rec_valid, uint64_t dat_time, uint64_t rec_time) { return rec_valid && rec_time >= dat_time; }

static inline int cpk_unchanged(int dat_same, int coherent, int newest_has_rec, int rec_same) { return dat_same && (!coherent || (newest_has_rec && rec_same)); }

/* kept: the CPK_KEEP_RECENT newest and the newest of every episode and half, so a long run of one episode never pushes out another's */
static inline void cpk_mark_kept(cpk_copy *c, int n)
{
    for (int i = 0; i < n; i++) {
        int newer = 0, newer_same_group = 0;
        for (int j = 0; j < n; j++)
            if (c[j].has_dat && c[j].seq > c[i].seq) newer++, newer_same_group += c[j].group == c[i].group;
        c[i].keep = c[i].has_dat && (newer < CPK_KEEP_RECENT || !newer_same_group);
    }
}

#endif
