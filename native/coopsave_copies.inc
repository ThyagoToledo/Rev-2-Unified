/* coopsave_copies.inc: earlier copies of the co-op save pair, taken before it is overwritten or deleted (rules in coopsave_copies_logic.h).
 * Included by coopsave.c and tests/test_coopsave_copies.c, which define CLOG. Runs on the game's storage thread inside the save call: a few small files.
 * Every failure is only logged: the save goes on. */
#include "coopsave_copies_logic.h"

#define CPK_MAX 64

static int cpk_stat(const wchar_t *path, uint64_t *time, uint64_t *size)
{
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fa) || (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    if (time) *time = (uint64_t)fa.ftLastWriteTime.dwHighDateTime << 32 | fa.ftLastWriteTime.dwLowDateTime;
    if (size) *size = (uint64_t)fa.nFileSizeHigh << 32 | fa.nFileSizeLow;
    return 1;
}
static int cpk_read_record(const wchar_t *path, cps_rec *r)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD got = 0;
    int ok = ReadFile(h, r, sizeof *r, &got, NULL) && got == sizeof *r;
    CloseHandle(h);
    return ok && cps_rec_valid(r);
}
static int cpk_same_file(const wchar_t *a, const wchar_t *b)
{
    HANDLE x = CreateFileW(a, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    HANDLE y = CreateFileW(b, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    int same = x != INVALID_HANDLE_VALUE && y != INVALID_HANDLE_VALUE && GetFileSize(x, NULL) == GetFileSize(y, NULL);
    while (same) {
        unsigned char p[4096], q[4096];
        DWORD np = 0, nq = 0;
        same = ReadFile(x, p, sizeof p, &np, NULL) && ReadFile(y, q, sizeof q, &nq, NULL) && np == nq && !memcmp(p, q, np);
        if (!np) break;
    }
    if (x != INVALID_HANDLE_VALUE) CloseHandle(x);
    if (y != INVALID_HANDLE_VALUE) CloseHandle(y);
    return same;
}
/* CopyFileW keeps the source's write time: the player sees when each copy was saved, and a restored pair stays coherent */
static int cpk_copy_file(const wchar_t *src, const wchar_t *dst, const wchar_t *tmp)
{
    if (!CopyFileW(src, tmp, FALSE)) return 0;
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    int ok = h != INVALID_HANDLE_VALUE && FlushFileBuffers(h);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    ok = ok && MoveFileExW(tmp, dst, MOVEFILE_WRITE_THROUGH);
    if (!ok) {
        DWORD err = GetLastError();
        DeleteFileW(tmp);
        SetLastError(err);
    }
    return ok;
}
static void cpk_path(wchar_t *out, const wchar_t *folder, uint32_t hash, unsigned seq, unsigned group, int rec)
{
    char name[CPK_NAME_MAX];
    cpk_name(name, sizeof name, hash, seq, group, rec);
    _snwprintf(out, MAX_PATH, L"%ls\\%hs", folder, name);
    out[MAX_PATH - 1] = 0;
}
static int cpk_list(const wchar_t *folder, uint32_t hash, cpk_copy *c)
{
    wchar_t pattern[MAX_PATH];
    _snwprintf(pattern, MAX_PATH, L"%ls\\%08x_*", folder, (unsigned)hash);
    pattern[MAX_PATH - 1] = 0;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        char name[CPK_NAME_MAX];
        unsigned seq, group;
        int rec, i = 0;
        if (!WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, sizeof name, NULL, NULL) || !cpk_parse(name, hash, &seq, &group, &rec)) continue;
        while (i < n && (c[i].seq != seq || c[i].group != group)) i++;
        if (i == CPK_MAX) continue;
        if (i == n) memset(&c[n++], 0, sizeof c[0]), c[i].seq = seq, c[i].group = group;
        if (rec) c[i].has_rec = 1;
        else c[i].has_dat = 1;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}
static void cpk_prune(const wchar_t *folder, uint32_t hash)
{
    cpk_copy c[CPK_MAX];
    int n = cpk_list(folder, hash, c);
    cpk_mark_kept(c, n);
    for (int i = 0; i < n; i++) {
        if (c[i].keep) continue;
        wchar_t path[MAX_PATH];
        for (int rec = 0; rec < 2; rec++) {   /* .dat first: a half-removed copy is never a .dat left without its .rec */
            if (!(rec ? c[i].has_rec : c[i].has_dat)) continue;
            cpk_path(path, folder, hash, c[i].seq, c[i].group, rec);
            if (!DeleteFileW(path)) {
                CLOG("earlier copy %u not removed (error %lu)", c[i].seq, GetLastError());
                break;
            }
        }
    }
}
/* keeps the pair that is about to be replaced or deleted; COOPSAVE_MODEL_BEFORE_COPIES: the mod before the copies */
static void cpk_backup(const wchar_t *dir, uint32_t hash, const wchar_t *dat, const wchar_t *rec)
{
#ifdef COOPSAVE_MODEL_BEFORE_COPIES
    (void)dir, (void)hash, (void)dat, (void)rec;
    return;
#endif
    uint64_t dat_time = 0, dat_size = 0, rec_time = 0;
    if (!cpk_stat(dat, &dat_time, &dat_size) || !dat_size) return;
    wchar_t folder[MAX_PATH], to_dat[MAX_PATH], to_rec[MAX_PATH], tmp[MAX_PATH];
    _snwprintf(folder, MAX_PATH, L"%ls\\%hs", dir, CPK_FOLDER);
    folder[MAX_PATH - 1] = 0;
    if (!CreateDirectoryW(folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        CLOG("earlier copy NOT made: no folder (error %lu)", GetLastError());
        return;
    }
    static cps_rec r;   /* (23 KB: not on the stack of the storage thread) */
    int valid = cpk_stat(rec, &rec_time, NULL) && cpk_read_record(rec, &r);
    int coherent = cpk_pair_coherent(valid, dat_time, rec_time);
    cpk_copy c[CPK_MAX];
    int n = cpk_list(folder, hash, c), newest = -1;
    unsigned top = 0;
    for (int i = 0; i < n; i++) {
        if (c[i].seq > top) top = c[i].seq;
        if (c[i].has_dat && (newest < 0 || c[i].seq > c[newest].seq)) newest = i;
    }
    if (newest >= 0) {
        cpk_path(to_dat, folder, hash, c[newest].seq, c[newest].group, 0);
        cpk_path(to_rec, folder, hash, c[newest].seq, c[newest].group, 1);
        if (cpk_unchanged(cpk_same_file(dat, to_dat), coherent, c[newest].has_rec, c[newest].has_rec && cpk_same_file(rec, to_rec))) return;
    }
    unsigned seq = top + 1, group = coherent ? cpk_group(&r) : 0;
    cpk_path(to_dat, folder, hash, seq, group, 0);
    cpk_path(to_rec, folder, hash, seq, group, 1);
    _snwprintf(tmp, MAX_PATH, L"%ls\\%08x.tmp", folder, (unsigned)hash);
    tmp[MAX_PATH - 1] = 0;
    /* .rec first: the .dat under its final name is what makes the copy count */
    if (coherent && !cpk_copy_file(rec, to_rec, tmp)) {
        CLOG("earlier copy NOT made: record (error %lu)", GetLastError());
        return;
    }
    if (!cpk_copy_file(dat, to_dat, tmp)) {
        CLOG("earlier copy NOT made: save (error %lu)", GetLastError());
        if (coherent) DeleteFileW(to_rec);
        return;
    }
    CLOG("earlier copy %u kept (episode %u, half %u%s)", seq, group / 2, group % 2 + 1, coherent ? "" : ", without record: it did not match the save");
    cpk_prune(folder, hash);
}
