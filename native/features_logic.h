/* The mod's parts that can be switched off on their own: "Rev2 Unified.ini" beside the DLL / .asi, true / false values only, so that REModManager lists them as check boxes.
 * Pure rules (tests/test_features.c); menu.c reads and writes the file. No file or no key: the part is on. */
#ifndef FEATURES_LOGIC_H
#define FEATURES_LOGIC_H
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define FT_FILE "Rev2 Unified.ini"
#define FT_COOP "coop"
#define FT_GUNS "secondary_weapons"
#define FT_HEAL "support_healing"

static inline int ft_same(const char *a, size_t n, const char *word)
{
    if (n != strlen(word)) return 0;
    for (size_t i = 0; i < n; i++)
        if (tolower((unsigned char)a[i]) != word[i]) return 0;
    return 1;
}

/* the value's place in `text`; its length, 0 = no such key */
static inline size_t ft_find(const char *text, const char *key, const char **value)
{
    for (const char *l = text; l && *l; l = strchr(l, '\n'), l = l ? l + 1 : NULL) {
        const char *end = l + strcspn(l, "\r\n"), *k = l;
        while (k < end && (*k == ' ' || *k == '\t')) k++;
        const char *eq = memchr(k, '=', (size_t)(end - k));
        if (!eq || *k == ';' || *k == '#' || *k == '[') continue;
        const char *ke = eq, *v = eq + 1;
        while (ke > k && (ke[-1] == ' ' || ke[-1] == '\t')) ke--;
        if (!ft_same(k, (size_t)(ke - k), key)) continue;
        while (v < end && (*v == ' ' || *v == '\t')) v++;
        size_t n = 0;
        while (v + n < end && isalnum((unsigned char)v[n])) n++;
        *value = v;
        return n;
    }
    return 0;
}

/* 1 on, 0 off, -1 not in the file (or not a yes / no value) */
static inline int ft_read(const char *text, const char *key)
{
    const char *v = NULL;
    size_t n = ft_find(text, key, &v);
    if (ft_same(v ? v : "", n, "true") || ft_same(v ? v : "", n, "1")) return 1;
    if (n && (ft_same(v, n, "false") || ft_same(v, n, "0"))) return 0;
    return -1;
}

/* the same text with that one value changed; 0 = the key is not there or `out` is too small */
static inline int ft_write(const char *text, const char *key, int on, char *out, size_t size)
{
    const char *v = NULL;
    size_t n = ft_find(text, key, &v);
    if (!n) return 0;
    int len = snprintf(out, size, "%.*s%s%s", (int)(v - text), text, on ? "true" : "false", v + n);
    return len >= 0 && (size_t)len < size;
}

#ifndef CP_SESS_NOHEAL
#define CP_SESS_NOHEAL 0x40u
#endif
/* do Moira and Natalia heal by themselves, as in the game? In a session the host decides; `part` = the file's value: only an explicit false turns it off */
static inline int ft_heal(int in_session, unsigned sess_flags, int part)
{
#ifdef FT_MODEL_BEFORE_HEAL
    (void)in_session, (void)sess_flags, (void)part;
    return 1;
#else
    return in_session ? !(sess_flags & CP_SESS_NOHEAL) : part != 0;
#endif
}

/* the weapons: `level` = rev2_coop.ini p2_guns (0..2), `part` = the file's value (ft_read) */
static inline int ft_guns(int level, int part) { return part == 0 ? 0 : level; }

/* The menu switched them. With the file its value carries the "off", so that ticking the box in the manager is enough to get them back. */
static inline void ft_guns_set(int *level, int *part, int on)
{
    if (on && *level < 1) *level = 1;
    if (*part >= 0) *part = on != 0;
    else if (!on) *level = 0;
}

#endif
