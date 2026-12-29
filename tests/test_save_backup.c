/* -DSB_MODEL_BEFORE_BACKUP (3eacedd: the offline grant never looks at the save) must fail. */
#include <stdio.h>
#include <string.h>
#include "../native/save_backup.h"

static int g_fail, g_ok;
#define CHECK(c) do { if (c) g_ok++; else g_fail++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static void put(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    if (f) fputs(text, f), fclose(f);
}

static int holds(const char *path, const char *text)
{
    char b[64] = {0};
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    return n == strlen(text) && !strcmp(b, text);
}

int main(void)
{
    char a[600], dir[600];
    CHECK(sb_source_path(a, sizeof a, "c:/steam", 42) && !strcmp(a, "c:/steam\\userdata\\42\\287290\\remote\\DATA0.DAT"));
    CHECK(!sb_source_path(a, sizeof a, "c:/steam", 0) && !sb_source_path(a, sizeof a, "", 42));
    SYSTEMTIME t = {0};
    t.wYear = 2026, t.wMonth = 12, t.wDay = 28, t.wHour = 9, t.wMinute = 5, t.wSecond = 7;
    CHECK(sb_dest_path(dir, a, sizeof a, "c:\\x\\rev2_coop.ini", &t) && !strcmp(dir, "c:\\x\\backup") && !strcmp(a, "c:\\x\\backup\\DATA0.pre-moira-20261228-090507.DAT"));
    CHECK(!sb_dest_path(dir, a, sizeof a, "", &t));

    DeleteFileA("build\\sb_src.dat"), DeleteFileA("build\\sb_dst.dat");
    CHECK(sb_copy("build\\sb_src.dat", "build\\sb_dst.dat") != 0);   /* no save: no copy */
    put("build\\sb_src.dat", "one");
    CHECK(sb_copy("build\\sb_src.dat", "build\\sb_dst.dat") == 0 && holds("build\\sb_dst.dat", "one") && holds("build\\sb_src.dat", "one"));
    put("build\\sb_src.dat", "two");
    CHECK(sb_copy("build\\sb_src.dat", "build\\sb_dst.dat") != 0 && holds("build\\sb_dst.dat", "one"));   /* never replaced */
    CHECK(GetFileAttributesA("build\\sb_dst.dat.tmp") == INVALID_FILE_ATTRIBUTES);

    CHECK(!sb_may_grant(0, 0) && sb_may_grant(0, 1) && sb_may_grant(1, 0));
    printf("test_save_backup: %d ok, %d failed\n", g_ok, g_fail);
    return g_fail != 0;
}
