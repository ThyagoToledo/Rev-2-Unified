/*
 * The earlier copies of the co-op save (native/coopsave_copies.inc), offline, in a new folder under %TEMP% only:
 * a save call is modelled as coopsave.c does it (copy the current pair, write .dat, then .rec; delete = copy, delete both). Built with
 * COOPSAVE_MODEL_BEFORE_COPIES (no copies: another episode or a delete loses the co-op progress) the checks have to fail (tests/build.sh).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

static int logged_failures;
#define CLOG(...) (logged_failures += strstr(clog_fmt(__VA_ARGS__), "NOT") != NULL)
#define clog_fmt(fmt, ...) (fmt)
#include "../native/coopsave_copies.inc"

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

#define HASH 0x1234abcdu
static wchar_t root[MAX_PATH], dat[MAX_PATH], rec[MAX_PATH], folder[MAX_PATH];

static void put_file(const wchar_t *path, const void *d, unsigned n)
{
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD w = 0;
    CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, d, n, &w, NULL) && w == n);
    CloseHandle(h);
}
static int get_file(const wchar_t *path, void *d, unsigned n)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD r = 0;
    if (h == INVALID_HANDLE_VALUE) return -1;
    if (!ReadFile(h, d, n, &r, NULL)) r = 0;
    CloseHandle(h);
    return (int)r;
}
static void make_record(cps_rec *r, int stage, int episode)
{
    static uint8_t slot[CPS_SLOT_BYTES];
    memset(slot, 0, sizeof slot);
    cps_wr32(slot + CPS_S_STAGE, (uint32_t)stage), cps_wr32(slot + CPS_S_EPISODE, (uint32_t)episode);
    cps_rec_from_slot(r, slot);
}
/* one FileWrite of the game; the .dat content is its tag */
static void save(int tag, int stage, int episode)
{
    cps_rec r;
    make_record(&r, stage, episode);
    cpk_backup(root, HASH, dat, rec);
    put_file(dat, &tag, sizeof tag);
    put_file(rec, &r, sizeof r);
}
static void erase(void)
{
    cpk_backup(root, HASH, dat, rec);
    DeleteFileW(dat), DeleteFileW(rec);
}
static int count(void)
{
    cpk_copy c[CPK_MAX];
    int n = cpk_list(folder, HASH, c), k = 0;
    for (int i = 0; i < n; i++) k += c[i].has_dat;
    return k;
}
/* the copy whose .dat holds the tag: 0 none; with_rec = it has a .rec, stage = that record's stage */
static int find(int tag, int *with_rec, int *stage)
{
    cpk_copy c[CPK_MAX];
    int n = cpk_list(folder, HASH, c);
    for (int i = 0; i < n; i++) {
        wchar_t p[MAX_PATH];
        int got = 0;
        cps_rec r;
        cpk_path(p, folder, HASH, c[i].seq, c[i].group, 0);
        if (!c[i].has_dat || get_file(p, &got, sizeof got) != sizeof got || got != tag) continue;
        cpk_path(p, folder, HASH, c[i].seq, c[i].group, 1);
        if (with_rec) *with_rec = c[i].has_rec && cpk_read_record(p, &r);
        if (stage) *stage = c[i].has_rec && cpk_read_record(p, &r) ? (int)cps_rec_field(&r, CPS_S_STAGE) : 0;
        return 1;
    }
    return 0;
}
/* only what this test created, inside its own folder */
static void wipe(const wchar_t *dir)
{
    wchar_t p[MAX_PATH];
    WIN32_FIND_DATAW fd;
    _snwprintf(p, MAX_PATH, L"%ls\\*", dir);
    HANDLE h = FindFirstFileW(p, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            _snwprintf(p, MAX_PATH, L"%ls\\%ls", dir, fd.cFileName);
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileW(p);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir);
}

static void test_rules(void)
{
    char name[CPK_NAME_MAX];
    unsigned seq = 0, group = 0;
    int is_rec = -1;
    cpk_name(name, sizeof name, HASH, 7, 5, 0);
    CHECK(!strcmp(name, "1234abcd_000007_ep2-half2.dat"));
    CHECK(cpk_parse(name, HASH, &seq, &group, &is_rec) && seq == 7 && group == 5 && !is_rec);
    CHECK(!cpk_parse(name, HASH + 1, &seq, &group, &is_rec));
    CHECK(!cpk_parse("1234abcd_000007_ep2-half2.dat.bak", HASH, &seq, &group, &is_rec));
    CHECK(!cpk_parse("1234abcd_000007_ep2-half2 - Copy.dat", HASH, &seq, &group, &is_rec));
    CHECK(!cpk_parse("1234abcd.tmp", HASH, &seq, &group, &is_rec));
    CHECK(cpk_pair_coherent(1, 10, 10) && cpk_pair_coherent(1, 10, 11) && !cpk_pair_coherent(1, 10, 9) && !cpk_pair_coherent(0, 10, 11));
    cps_rec r;
    make_record(&r, 254, 2);
    CHECK(cpk_group(&r) == 5);
    r.temp[CPS_S_DONE - CPS_T_OFF] = 1, r.crc = cps_rec_crc(&r);
    CHECK(cpk_group(&r) == 5 && cps_save_key(&r) == 0);
    r.crc ^= 1;
    CHECK(cpk_group(&r) == 0);
}

static void test_copies(void)
{
    int with_rec = 0, stage = 0, now = 0;
    save(1, 101, 1);
    CHECK(count() == 0);   /* nothing to keep before the first save */
    save(2, 102, 1);
    CHECK(count() == 1 && find(1, &with_rec, &stage) && with_rec && stage == 101);
    save(2, 102, 1);
    CHECK(count() == 2);
    save(2, 102, 1);
    CHECK(count() == 2);   /* unchanged content: no new copy */

    /* another episode saves many times: the last checkpoint of Episode 1 stays, the number of copies stays small */
    for (int i = 0; i < 40; i++) save(100 + i, 201, 2);
    CHECK(find(2, &with_rec, &stage) && with_rec && stage == 102);
    CHECK(count() == CPK_KEEP_RECENT + 1);
    CHECK(find(138, &with_rec, &stage) && with_rec && stage == 201 && find(134, NULL, NULL) && !find(133, NULL, NULL));

    /* delete from the game: what was there is kept first */
    erase();
    CHECK(get_file(dat, &now, sizeof now) < 0 && find(139, &with_rec, &stage) && with_rec && stage == 201);

    /* every episode and half once: one kept for each, on top of the recent ones */
    static const int stages[][2] = {{101, 1}, {151, 1}, {201, 2}, {251, 2}, {301, 3}, {351, 3}, {401, 4}, {451, 4}, {600, 5}, {700, 9}};
    for (int i = 0; i < 10; i++) save(200 + i, stages[i][0], stages[i][1]);
    for (int i = 0; i < 20; i++) save(300 + i, 101, 1);
    for (int i = 1; i < 10; i++) CHECK(find(200 + i, &with_rec, &stage) && with_rec && stage == stages[i][0]);
    CHECK(count() <= CPK_KEEP_RECENT + 10);
}

static void test_stale_record(void)
{
    /* the record step was lost: .dat is newer than .rec; the copy must not pair them */
    int with_rec = 1, tag = 900;
    save(899, 101, 1);
    put_file(dat, &tag, sizeof tag);
    HANDLE h = CreateFileW(rec, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    FILETIME old = {0, 0x01c00000};
    CHECK(SetFileTime(h, NULL, NULL, &old));
    CloseHandle(h);
    save(901, 101, 1);
    CHECK(find(900, &with_rec, NULL) && !with_rec);
}

static void test_foreign_and_leftovers(void)
{
    wchar_t mine[MAX_PATH], orphan[MAX_PATH];
    char c = 'x';
    _snwprintf(mine, MAX_PATH, L"%ls\\1234abcd_000001_ep1-half1 - Copy.dat", folder);
    cpk_path(orphan, folder, HASH, 2, 3, 1);
    CreateDirectoryW(folder, NULL);
    put_file(mine, &c, 1);
    put_file(orphan, &c, 1);
    save(950, 101, 1);
    save(951, 101, 1);
    CHECK(find(950, NULL, NULL));
    CHECK(get_file(mine, &c, 1) == 1);
    CHECK(get_file(orphan, &c, 1) < 0);
}

int main(void)
{
    wchar_t temp[MAX_PATH], blocker[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    _snwprintf(root, MAX_PATH, L"%lsrev2_copies_test_%lu_%lu", temp, GetCurrentProcessId(), GetTickCount());
    CHECK(CreateDirectoryW(root, NULL));
    if (fails) return 1;
    _snwprintf(folder, MAX_PATH, L"%ls\\%hs", root, CPK_FOLDER);
    _snwprintf(dat, MAX_PATH, L"%ls\\save.dat", root);
    _snwprintf(rec, MAX_PATH, L"%ls\\save.rec", root);

    test_rules();
    test_copies();
    test_stale_record();
    test_foreign_and_leftovers();

    /* the copies cannot be written (a file sits where the folder goes): logged, the save itself goes through untouched */
    wipe(folder);
    _snwprintf(blocker, MAX_PATH, L"%ls", folder);
    put_file(blocker, "x", 1);
    int before = logged_failures, now = 0;
    save(960, 101, 1);
    save(961, 101, 1);
    CHECK(get_file(dat, &now, sizeof now) == sizeof now && now == 961);
#ifndef COOPSAVE_MODEL_BEFORE_COPIES
    CHECK(logged_failures > before);
#endif
    (void)before;
    DeleteFileW(blocker);
    wipe(root);
    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
