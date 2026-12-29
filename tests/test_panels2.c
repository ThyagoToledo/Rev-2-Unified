/* The rules of the F6 / F11 / F12 panels (native/panel_logic.h, skill_logic.h, report_logic.h, help_logic.h). Each -D*_MODEL_BEFORE_* drops one rule and must fail. */
#include <stdio.h>
#include <string.h>
#include "../native/panel_logic.h"
#include "../native/skill_logic.h"
#include "../native/report_logic.h"
#include "../native/help_logic.h"

static int g_fail, g_ok;
#define CHECK(c) do { if (c) g_ok++; else g_fail++, printf("FAIL line %d: %s\n", __LINE__, #c); } while (0)

static int skill(unsigned id)
{
    for (int i = 0; i < SK_COUNT; i++)
        if (sk_defs[i].id == id) return i;
    return 0;
}

static void test_target(void)
{
    const int both[2] = {0, 1};
    unsigned moira_human[2] = {1, 0}, claire_human[2] = {0, 1}, split[2] = {0, 0}, none[2] = {1, 1};
    CHECK(pn_initial_target(moira_human, both, 2) == 1);
    CHECK(pn_initial_target(claire_human, both, 2) == 0);
    CHECK(pn_initial_target(split, both, 2) == 0);
    CHECK(pn_initial_target(none, both, 2) == 0);
    char line[160];
    pn_given_text(line, sizeof line, "Munição de pistola", "Moira");
    CHECK(!strcmp(line, "Munição de pistola: entregue para Moira"));
}

static void test_buy(void)
{
    sk_state st[SK_COUNT] = {{0}};
    int root = skill(0x1000 + 0x600), dodge = skill(0x1200), deep = skill(0x1400), one = skill(0x3300);
    CHECK(sk_defs[root].id == 0x1600 && sk_max(root) == 3 && sk_max(one) == 1);
    CHECK(sk_check(root, st, 300, 300, 0) == SK_OK);
    CHECK(sk_check(root, st, 299, 300, 0) == SK_R_BP);
    CHECK(sk_check(root, st, 0, 300, 1) == SK_OK);        /* free */
    CHECK(sk_check(root, st, 999999, 0, 0) == SK_R_PRICE);   /* no price is not free */
    CHECK(sk_check(dodge, st, 99999, 600, 0) == SK_R_LOCKED);
    CHECK(sk_check(dodge, st, 99999, 600, 1) == SK_R_LOCKED);   /* free keeps the tree's order */
    st[skill(0x4100)] = (sk_state){0, 1, 1};
    CHECK(sk_check(dodge, st, 99999, 600, 0) == SK_OK);
    st[skill(0x0900)] = (sk_state){0, 1, 1};
    CHECK(!sk_unlocked(deep, st));                        /* needs both columns of the row above */
    st[skill(0x1300)] = (sk_state){0, 1, 1};
    CHECK(!sk_unlocked(deep, st));
    st[skill(0x0400)] = (sk_state){0, 1, 1};
    CHECK(sk_unlocked(deep, st));
    CHECK(sk_price_id(root, st) == 0x1600);
    st[root] = sk_after_buy(root, st);
    CHECK(st[root].owned && st[root].on && st[root].level == 0 && sk_level(root, st) == 1);
    CHECK(sk_price_id(root, st) == 0x1601);
    st[root] = sk_after_buy(root, st);
    CHECK(sk_price_id(root, st) == 0x1602 && !sk_complete(root, st));
    st[root] = sk_after_buy(root, st);
    CHECK(sk_complete(root, st) && sk_check(root, st, 99999, 1, 0) == SK_R_COMPLETE && sk_check(root, st, 99999, 1, 1) == SK_R_COMPLETE);
    CHECK(sk_at_max(one).level == 0 && sk_at_max(root).level == 2);
    CHECK(sk_bp_add(5) == 10005 && sk_bp_add(SK_BP_MAX - 1) == SK_BP_MAX && sk_bp_add(0xFFFFFFF0u) == 0xFFFFFFF0u);
    char v[48];
    sk_value_text(v, sizeof v, root, st, 0, 0, 0);
    CHECK(!strcmp(v, "3/3  completa"));
    for (int i = 0; i < SK_COUNT; i++) {   /* every requirement points at a skill that exists */
        for (int col = 0; col < 7; col++) {
            if (!(sk_defs[i].req & SK_C(col))) continue;
            int found = 0;
            for (int j = 0; j < SK_COUNT; j++) found += sk_defs[j].table == sk_defs[i].table && sk_defs[j].row + 1 == sk_defs[i].row && sk_defs[j].col == col;
            CHECK(found == 1);
        }
    }
}

static void test_switch(void)
{
    pn_input_t in = {0};
    const int all = PN_B_HELP | PN_B_DEBUG | PN_W_GAME;
    CHECK(pn_input_step(&in, PN_B_HELP, all, 0) == 0 && in.open == PN_B_HELP);
    pn_input_step(&in, 0, all, 10);
    CHECK(pn_input_step(&in, PN_B_SKILLS, all, 20) == PN_B_SWITCH && in.open == PN_B_SKILLS && pn_input_swallow(&in));
    CHECK(pn_input_step(&in, PN_B_SKILLS | PN_B_OK, all, 30) == 0);   /* keys up first */
    pn_input_step(&in, 0, all, 40);
    CHECK(pn_input_step(&in, PN_B_TOGGLE, all, 50) == PN_B_SWITCH && in.open == PN_B_TOGGLE);
    pn_input_step(&in, 0, all, 60);
    CHECK(pn_input_step(&in, PN_B_DEBUG, all, 70) == PN_B_SWITCH && in.open == PN_B_DEBUG);
    pn_input_step(&in, 0, all, 80);
    CHECK(pn_input_step(&in, PN_B_DEBUG, all, 90) == PN_B_TOGGLE);   /* its own key closes */
    pn_input_close(&in);
    pn_input_step(&in, 0, all, 100);
    const int cutscene = PN_B_HELP | PN_B_DEBUG;
    CHECK(pn_input_step(&in, PN_B_SKILLS, cutscene, 110) == 0 && !in.open);
    pn_input_step(&in, 0, cutscene, 120);
    pn_input_step(&in, PN_B_HELP, cutscene, 130);
    pn_input_step(&in, 0, cutscene, 140);
    CHECK(pn_input_step(&in, PN_B_SKILLS, cutscene, 150) == 0 && in.open == PN_B_HELP);
}

static void test_ring(void)
{
    static rp_ring r;
    char s[16];
    CHECK(!rp_get(&r, 0));
    for (int i = 1; i <= 13; i++) snprintf(s, sizeof s, "e%d", i), rp_push(&r, s);
    CHECK(r.count == 10 && rp_get(&r, 0) && !strcmp(rp_get(&r, 0), "e4") && rp_get(&r, 9) && !strcmp(rp_get(&r, 9), "e13") && !rp_get(&r, 10));
    CHECK(rp_is_error("shot: cannot write x") && !rp_is_error("panel: god 1") && !rp_is_error("event: erro do mod: cannot"));
}

static int clean(const char *in, const char *bad, const char *keep)
{
    static const char *const secrets[] = {"maria", "PC-SALA", "", "203.host.example"};
    char out[600];
    rp_scrub(in, out, sizeof out, secrets, 4);
    int ok = !strstr(out, bad) && strstr(out, keep);
    if (!ok) printf("  scrub: %s -> %s\n", in, out);
    return ok;
}

static void test_privacy(void)
{
    CHECK(clean("shot: C:\\Users\\Maria\\Game Folder\\rev2_coop\\shots\\shot0001_005.bmp (1920x1080)", "Users", "shot0001_005.bmp (1920x1080)"));
    CHECK(clean("copy to E:/SteamLibrary/userdata/12345/DATA0.DAT", "12345", "DATA0.DAT"));
    CHECK(clean("join 192.168.0.14:28410 ok", "192.168", ":28410 ok"));
    CHECK(clean("steam: you are 76561198000000000 \"Fulano de Tal\", pipe x", "76561198000000000", "pipe x"));
    CHECK(clean("steam: you are 76561198000000000 \"Fulano de Tal\", pipe x", "Fulano", "<steamid>"));
    CHECK(clean("hello MARIA on pc-sala", "MARIA", "hello <nome> on <nome>"));
    CHECK(clean("target 203.host.example refused", "203.host", "refused"));
    CHECK(clean("settings: name 'Zeca', character claire", "Zeca", "character claire"));
    CHECK(clean("versão 0.4.0, HP 1000/1000, área 12", "<", "versão 0.4.0, HP 1000/1000, área 12"));
}

static void test_keys(void)
{
    int def[PN_K_COUNT] = {PN_VK_DEFAULT, PN_VK_HELP, PN_VK_SHOT, PN_VK_SKILLS, PN_VK_DEBUG}, vk[PN_K_COUNT];
    memcpy(vk, def, sizeof vk);
    pn_keys_resolve(vk, 0x77);
    CHECK(!memcmp(vk, def, sizeof vk));
    memcpy(vk, def, sizeof vk);
    vk[PN_K_HELP] = PN_VK_DEFAULT;   /* help on F10, taken by the items: back to F6 */
    pn_keys_resolve(vk, 0x77);
    CHECK(vk[PN_K_ITEMS] == PN_VK_DEFAULT && vk[PN_K_HELP] == PN_VK_HELP);
    memcpy(vk, def, sizeof vk);
    pn_keys_resolve(vk, PN_VK_SHOT);   /* the player put "unstuck" on F7: no second use of it */
    CHECK(vk[PN_K_SHOT] == 0 && vk[PN_K_HELP] == PN_VK_HELP);
    memcpy(vk, def, sizeof vk);
    vk[PN_K_ITEMS] = 0, vk[PN_K_DEBUG] = 0;
    pn_keys_resolve(vk, 0x77);
    CHECK(!vk[PN_K_ITEMS] && !vk[PN_K_DEBUG]);
}

static void test_help(void)
{
    const char *const names[PN_K_COUNT + 1] = {"F10", "F6", "F7", "F11", "F12", "F8"};
    char line[96];
    for (int p = 0; p < HP_PAGES; p++) {
        int n = 0;
        for (; hp_line(p, n, names, line, sizeof line); n++) CHECK(!strchr(line, '{') && strlen(line) < sizeof line - 1);
        CHECK(n > 0 && n <= PN_VISIBLE);
    }
    CHECK(hp_line(1, 2, names, line, sizeof line) && !strcmp(line, "F7: print da tela sem os painéis do mod"));
    CHECK(!hp_line(HP_PAGES, 0, names, line, sizeof line));
}

int main(void)
{
    test_target();
    test_buy();
    test_switch();
    test_ring();
    test_privacy();
    test_keys();
    test_help();
    printf("panels2: %d checks ok, %d failed\n", g_ok, g_fail);
    return g_fail != 0;
}
