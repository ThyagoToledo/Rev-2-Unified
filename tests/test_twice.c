/* The mod installed twice (dinput8.dll and an .asi): the second copy in one process stays off, and a copy that was unloaded does not count.
 *   test_twice.exe <dinput8.dll of the mod> */
#include <stdio.h>
#include <string.h>
#include <windows.h>

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static int count(const char *path, const char *what)
{
    static char b[1 << 20];
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    b[fread(b, 1, sizeof b - 1, f)] = 0;
    fclose(f);
    int n = 0;
    for (char *p = b; (p = strstr(p, what)); p++) n++;
    return n;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char dir[MAX_PATH], a[MAX_PATH + 40], c[MAX_PATH + 40], log[MAX_PATH + 40];
    GetTempPathA(sizeof dir, dir);
    snprintf(a, sizeof a, "%srev2_twice_%lu_a.dll", dir, GetCurrentProcessId());
    snprintf(c, sizeof c, "%srev2_twice_%lu_b.asi", dir, GetCurrentProcessId());
    snprintf(log, sizeof log, "%srev2_twice_%lu.log", dir, GetCurrentProcessId());
    CHECK(CopyFileA(argv[1], a, FALSE) && CopyFileA(argv[1], c, FALSE));
    SetEnvironmentVariableA("REV2_LOG", log);
    HMODULE one = LoadLibraryA(a);
    CHECK(one && count(log, "installed twice") == 0);
    FreeLibrary(one);
    one = LoadLibraryA(a);
    CHECK(one && count(log, "installed twice") == 0);
    HMODULE two = LoadLibraryA(c);
    CHECK(two && count(log, "installed twice") == 1 && count(log, "gate: ") == 2);
    CHECK(two && GetProcAddress(two, "DirectInput8Create"));
    FreeLibrary(two), FreeLibrary(one);
    DeleteFileA(a), DeleteFileA(c), DeleteFileA(log);
    printf("test_twice: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
