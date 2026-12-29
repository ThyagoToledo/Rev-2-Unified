/* A copy of the solo campaign save before Moira gets a gun offline: the gun is written into the real DATA0.DAT. tests/test_save_backup.c */
#ifndef SAVE_BACKUP_H
#define SAVE_BACKUP_H
#include <windows.h>
#include <stdio.h>

/* 0 = no Steam folder or nobody signed in */
static inline int sb_source_path(char *out, size_t size, const char *steam, unsigned long user)
{
    if (!steam || !steam[0] || !user) return 0;
    int n = snprintf(out, size, "%s\\userdata\\%lu\\287290\\remote\\DATA0.DAT", steam, user);
    return n > 0 && (size_t)n < size;
}

/* <folder of the ini>\backup, one dated name per copy */
static inline int sb_dest_path(char *dir, char *out, size_t size, const char *ini, const SYSTEMTIME *t)
{
    const char *cut = NULL;
    for (const char *p = ini; p && *p; p++)
        if (*p == '\\' || *p == '/') cut = p;
    if (!cut) return 0;
    int n = snprintf(dir, size, "%.*s\\backup", (int)(cut - ini), ini);
    int m = snprintf(out, size, "%s\\DATA0.pre-moira-%04u%02u%02u-%02u%02u%02u.DAT", dir, t->wYear, t->wMonth, t->wDay, t->wHour, t->wMinute, t->wSecond);
    return n > 0 && m > 0 && (size_t)m < size;
}

/* the original is only read; the copy appears under its name in one step and never replaces an earlier one. 0 = done, else GetLastError */
static inline DWORD sb_copy(const char *src, const char *dst)
{
    char tmp[MAX_PATH * 2];
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    if (!CopyFileA(src, tmp, FALSE)) return GetLastError();
    if (MoveFileExA(tmp, dst, MOVEFILE_WRITE_THROUGH)) return 0;
    DWORD err = GetLastError();
    DeleteFileA(tmp);
    return err;
}

/* online the co-op has its own save file */
static inline int sb_may_grant(int online, int backed_up)
{
#ifdef SB_MODEL_BEFORE_BACKUP
    (void)online, (void)backed_up;
    return 1;
#else
    return online || backed_up;
#endif
}
#endif
