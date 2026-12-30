/* The log's way to the disk (proxy.c, tests/test_logring.c). The game's threads put lines in memory; one writer thread takes them to the file, because a busy hard disk held
 * the game's own thread for up to 955 ms (playtest 2026-12-30). Until the writer runs (never from DllMain), after a crash and at the exit every line goes to the file at once. */
#include "logring_logic.h"
#ifndef LS_WRITE
#define LS_WRITE fwrite
#endif
#define LS_LINE 16384
#define LS_WAIT_MS 2000u   /* a crash or the exit never waits longer than this for a disk that hangs */
#define LS_SLOW_US 200000u

static CRITICAL_SECTION ls_lock, ls_file_lock;   /* the ring; the file (always taken first) */
static lr_ring ls_ring;
static char ls_path[MAX_PATH], ls_line[LS_LINE], ls_chunk[65536];
static FILE *ls_fp;
static HANDLE ls_wake;
static volatile LONG ls_running, ls_now;   /* ls_now > 0: a crash is being written down */

static void ls_init(void) { InitializeCriticalSection(&ls_lock), InitializeCriticalSection(&ls_file_lock); }

static int ls_enter(CRITICAL_SECTION *cs, DWORD wait_ms)
{
    DWORD began = GetTickCount();
    while (!TryEnterCriticalSection(cs)) {
        if (GetTickCount() - began >= wait_ms) return 0;
        Sleep(1);
    }
    return 1;
}

/* everything that waits goes to the file; 0 = not possible in time (it keeps waiting in memory) */
static int ls_drain(DWORD wait_ms)
{
    if (!ls_enter(&ls_file_lock, wait_ms)) return 0;
    if (!ls_fp && ls_path[0]) ls_fp = fopen(ls_path, "a");
    int ok = ls_fp != NULL, wrote = 0;
    while (ok) {
        if (!ls_enter(&ls_lock, wait_ms)) {
            ok = 0;
            break;
        }
        unsigned n = lr_take(&ls_ring, ls_chunk, sizeof ls_chunk), lost = n ? 0 : lr_lost(&ls_ring);
        LeaveCriticalSection(&ls_lock);
        if (lost) fprintf(ls_fp, "log: %u lines lost here (the disk was busy for too long)\n", lost), wrote = 1;
        if (!n) break;
        LS_WRITE(ls_chunk, 1, n, ls_fp);
        wrote = 1;
    }
    if (wrote) fflush(ls_fp);
    LeaveCriticalSection(&ls_file_lock);
    return ok;
}

static void ls_vput(int urgent, const char *stamp, const char *fmt, va_list ap)
{
    EnterCriticalSection(&ls_lock);
    int at = snprintf(ls_line, sizeof ls_line, "%s", stamp);
    int n = vsnprintf(ls_line + at, sizeof ls_line - (size_t)at - 1, fmt, ap);
    unsigned len = n < 0 ? (unsigned)at : (unsigned)at + (unsigned)n;
    if (len > sizeof ls_line - 2) len = sizeof ls_line - 2;
    ls_line[len++] = '\n';
    lr_put(&ls_ring, ls_line, len);
    int wake = urgent || lr_half(&ls_ring);
    LeaveCriticalSection(&ls_lock);
#ifndef LS_MODEL_BEFORE_WRITER
    if (ls_running && !ls_now) {
        if (wake) SetEvent(ls_wake);
        return;
    }
#endif
    (void)wake;
    ls_drain(LS_WAIT_MS);
}

static unsigned long long ls_us(void)
{
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f), QueryPerformanceCounter(&c);
    return (unsigned long long)((double)c.QuadPart * 1e6 / (double)f.QuadPart);
}

static void ls_put(const char *stamp, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    ls_vput(0, stamp, fmt, ap);
    va_end(ap);
}

static DWORD WINAPI ls_writer(LPVOID arg)
{
    (void)arg;
    unsigned told = 0;
    while (ls_running) {
        WaitForSingleObject(ls_wake, 100);
        unsigned long long began = ls_us();
        ls_drain(INFINITE);
        unsigned took = (unsigned)(ls_us() - began);
        if (took >= LS_SLOW_US && told++ < 200) ls_put("", "log: the disk took %u ms for the lines above (the game did not wait)", took / 1000u);
    }
    return 0;
}

/* never from DllMain: the loader lock */
static int ls_start(void)
{
    if (ls_running || !(ls_wake = CreateEventA(NULL, FALSE, FALSE, NULL))) return ls_running;
    ls_running = 1;
    HANDLE t = CreateThread(NULL, 0, ls_writer, NULL, 0, NULL);
    if (t) CloseHandle(t);
    else ls_running = 0;
    return ls_running;
}

static void ls_close(void)
{
    ls_running = 0;
    if (ls_wake) SetEvent(ls_wake);
    ls_drain(LS_WAIT_MS);
    if (!ls_enter(&ls_file_lock, LS_WAIT_MS)) return;
    if (ls_fp) fclose(ls_fp);
    ls_fp = NULL;
    LeaveCriticalSection(&ls_file_lock);
}
