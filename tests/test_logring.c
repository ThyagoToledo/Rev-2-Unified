/* The log in memory and its writer thread (native/logring_logic.h, native/logsink.inc) with a disk as slow as in the playtest of 2026-12-30. */
#include <windows.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static volatile LONG slow_ms;
static size_t slow_write(const void *p, size_t s, size_t n, FILE *f)
{
    if (slow_ms) Sleep((DWORD)slow_ms);
    return fwrite(p, s, n, f);
}
#define LS_WRITE slow_write
#include "../native/logsink.inc"

static int fails, oks;
#define CHECK(c) do { if (c) oks++; else fails++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static char text[4u << 20];
static unsigned read_file(void)
{
    FILE *f = fopen(ls_path, "r");
    unsigned n = f ? (unsigned)fread(text, 1, sizeof text - 1, f) : 0;
    if (f) fclose(f);
    text[n] = 0;
    return n;
}

static void t_ring(void)
{
    static lr_ring r;
    static char out[LR_CAP];
    char line[100];
    unsigned next = 0, seen = 0;
    int whole = 1;
    r.in = r.out = 0xFFFFFF00u - 0xFFFFFF00u % LR_CAP;   /* the counts pass 2^32 on the way */
    for (int round = 0; round < 12000; round++) {
        int n = snprintf(line, sizeof line, "%08u|abcdefghijklmnopqrstuvwxyz%.*s\n", next, (int)(next % 40), "0123456789012345678901234567890123456789");
        CHECK(lr_put(&r, line, (unsigned)n));
        next++;
        if (round % 97) continue;
        unsigned got = lr_take(&r, out, sizeof out - 1);
        out[got] = 0;
        for (char *p = out; *p; p = strchr(p, '\n') + 1) {
            unsigned id;
            whole &= sscanf(p, "%u|", &id) == 1 && id == seen, seen++;
        }
    }
    CHECK(whole && seen > 11000 && !r.lost);
    lr_take(&r, out, sizeof out);
    CHECK(lr_waiting(&r) == 0 && !lr_half(&r));
    memset(out, 'x', sizeof out);
    CHECK(lr_put(&r, out, LR_CAP - 10) && lr_half(&r) && !lr_put(&r, out, 11) && lr_put(&r, out, 10) && !lr_put(&r, out, 1));
    CHECK(lr_lost(&r) == 2 && lr_lost(&r) == 0);
    CHECK(lr_take(&r, out, 100) == 100 && lr_waiting(&r) == LR_CAP - 100);
}

static DWORD WINAPI hold_file(LPVOID ready)
{
    EnterCriticalSection(&ls_file_lock);
    SetEvent((HANDLE)ready);
    Sleep(LS_WAIT_MS + 1500);
    LeaveCriticalSection(&ls_file_lock);
    return 0;
}

static DWORD WINAPI put_many(LPVOID who)
{
    for (int i = 0; i < 500; i++) ls_put("", "T%d %d", (int)(size_t)who, i);
    return 0;
}

int main(void)
{
    t_ring();

    ls_init();
    snprintf(ls_path, sizeof ls_path, "build\\logring_%lu.log", GetCurrentProcessId());
    ls_put("s ", "before the writer %d", 1);
    read_file();
    CHECK(!strcmp(text, "s before the writer 1\n"));   /* a start that dies early leaves its lines, as before */

    CHECK(ls_start() && ls_start());
    slow_ms = 400;
    unsigned long long worst = 0;
    for (int i = 0; i < 100; i++) {
        unsigned long long t = ls_us();
        ls_put("s ", "L%d", i);
        t = ls_us() - t;
        if (t > worst) worst = t;
        if (worst >= 100000) break;
        Sleep(10);
    }
    CHECK(worst < 100000);   /* the game's thread never waits for the disk */
    slow_ms = 0;
    CHECK(ls_drain(LS_WAIT_MS));   /* what F12 does before it reads the file */
    read_file();
    int order = 1;
    char *at = text, want[32];
    for (int i = 0; i < 100; i++) {
        snprintf(want, sizeof want, "s L%d\n", i);
        char *p = strstr(at, want);
        if (!p) { order = 0; break; }
        at = p;
    }
    CHECK(order);
    Sleep(300);
    ls_drain(LS_WAIT_MS), read_file();
    CHECK(strstr(text, "log: the disk took ") != NULL);

    ls_put("", "waits for the writer only");
    Sleep(400);
    read_file();
    CHECK(strstr(text, "waits for the writer only\n") != NULL);

    HANDLE th[4];
    for (int i = 0; i < 4; i++) th[i] = CreateThread(NULL, 0, put_many, (LPVOID)(size_t)i, 0, NULL);
    WaitForMultipleObjects(4, th, TRUE, INFINITE);
    ls_drain(LS_WAIT_MS), read_file();
    int next[4] = {0}, lines_ok = 1, id, k;
    for (char *p = strstr(text, "\nT"); p && p[1]; p = strchr(p + 1, '\n'))
        if (p[1] == 'T') {
            if (sscanf(p + 1, "T%d %d", &id, &k) != 2 || id < 0 || id > 3 || k != next[id]) { lines_ok = 0; break; }
            next[id]++;
        }
    CHECK(lines_ok && next[0] == 500 && next[1] == 500 && next[2] == 500 && next[3] == 500);

    InterlockedIncrement(&ls_now);   /* a crash: the line is in the file when the call comes back */
    ls_put("", "crash line");
    read_file();
    CHECK(strstr(text, "crash line\n") != NULL);
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, NULL);
    CloseHandle(CreateThread(NULL, 0, hold_file, ready, 0, NULL));
    WaitForSingleObject(ready, INFINITE);
    DWORD t0 = GetTickCount();
    ls_put("", "crash line while the disk hangs");
    CHECK(GetTickCount() - t0 < LS_WAIT_MS + 1000);   /* late, never stuck */
    InterlockedDecrement(&ls_now);

    static char big[8000];
    memset(big, 'b', sizeof big - 1);
    for (int i = 0; i < 80; i++) ls_put("", "%s", big);   /* more than the ring holds while the file is taken */
    CHECK(ls_ring.lost > 0);
    Sleep(2200);
    ls_drain(LS_WAIT_MS), read_file();
    CHECK(strstr(text, "crash line while the disk hangs\n") && strstr(text, " lines lost here"));

    static char huge[40000];
    memset(huge, 'h', sizeof huge - 1);
    ls_put("", "%s", huge);
    ls_put("", "after the huge one");
    ls_put("", "last");
    ls_close();
    unsigned n = read_file();
    CHECK(strstr(text, "h\nafter the huge one\nlast\n") == text + n - 26);
    CHECK(!ls_fp && !lr_waiting(&ls_ring));
    ls_put("", "after the close");
    read_file();
    CHECK(strstr(text, "last\nafter the close\n") != NULL);
    if (ls_fp) fclose(ls_fp);
    DeleteFileA(ls_path);
    printf("test_logring: %d ok, %d failed\n", oks, fails);
    return fails != 0;
}
