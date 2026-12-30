/* debugpanel.inc: the F12 panel, the events seen from outside and the special log (rules: report_logic.h). Included by panel.inc. */
#define DB_LOG "debug: "
#define DB_LINES 16
#define DB_ROW_SAVE 0
#define DB_ROW_CLEAR 1
#define DB_ROW_FIRST 2
#define DB_TAIL_LINES 200
#define DB_TAIL_BYTES 65536

static const char *db_kind(unsigned kind) { return (kind & 0xFF) == 0 ? "humano" : (kind & 0xFF) == 1 ? "IA" : "puppet (parceiro remoto)"; }

static const char *db_item_name(unsigned id, char *buf, size_t size)
{
    for (int i = 0; i < PN_ITEMS; i++)
        if (pn_items[i].id == id) return pn_items[i].name;
    if (id == MG_LIGHT_ITEM) return "lanterna";
    if (!id) return "nada";
    snprintf(buf, size, "item 0x%X", id);
    return buf;
}

static const char *db_mode(char *buf, size_t size)
{
    cs_player_info pi;
    if (mg_online()) {
        int ping = g_rem_pid >= 0 && cs_player(g_cs, g_rem_pid, &pi) ? pi.rtt_ms : -1;
        if (ping >= 0) snprintf(buf, size, "co-op (%s), ping %d ms", cs_is_host(g_cs) ? "anfitrião" : "convidado", ping);
        else snprintf(buf, size, "co-op (%s), ping desconhecido", cs_is_host(g_cs) ? "anfitrião" : "convidado");
    } else {
        unsigned a = player_obj(0), b = player_obj(1);
        snprintf(buf, size, "offline%s", a && b && mg_human(rd32(a + 0x7920)) && mg_human(rd32(b + 0x7920)) ? ", tela dividida" : "");
    }
    return buf;
}

/* the state shown on the panel and written at the top of the special log */
static int db_state(char out[DB_LINES][96])
{
    int n = 0, in = game_in_episode();
    char mode[64], nbuf[2][24];
    snprintf(out[n++], 96, "Versão do mod: %s", R2_VERSION);
    if (in) snprintf(out[n++], 96, "Fase: área %u (0x%X)", story_area_id(), story_area_id());
    else snprintf(out[n++], 96, "Fase: fora de um capítulo");
    snprintf(out[n++], 96, "Modo: %s", db_mode(mode, sizeof mode));
    snprintf(out[n++], 96, "Cena em andamento: %s", in && (w_demo_running() || sc_playing(0xFFFFFFFFu)) ? "sim" : "não");
    for (int s = 0; s < 2; s++) {
        unsigned p = in ? player_obj(s) : 0;
        if (!p) {
            snprintf(out[n++], 96, "J%d: ausente", s + 1);
            continue;
        }
        unsigned hand = mg_hand(p), held = hand >= 1 && hand <= 3 ? equipped_item(p, (int)hand) : 0;
        snprintf(out[n++], 96, "J%d %s, %s", s + 1, pn_char_name(mg_char(p)), db_kind(rd32(p + 0x7920)));
        snprintf(out[n++], 96, "  HP %d/%d, ação 0x%X, posição %.1f %.1f %.1f", (int)rd32(p + 0x1A08), (int)rd32(p + 0x1A0C), rd32(p + 0x1A54), rdf(p + 0x40), rdf(p + 0x44), rdf(p + 0x48));
        snprintf(out[n++], 96, "  slot 1: %s  |  na mão: %s", db_item_name(equipped_item(p, 1), nbuf[0], sizeof nbuf[0]),
                 hand == 4 ? "lanterna" : db_item_name(held, nbuf[1], sizeof nbuf[1]));
    }
    return n;
}

/* events no other code reports, from the state of each pass */
static struct {
    unsigned obj[2], chr_human, area, hp_t[2];
    int hp[2], down[2], scene, key, count[2][64];
    uint32_t items_t, obj_t[2];
} g_db;

static void db_items(int s, unsigned p, int say)
{
    int now[64] = {0};
    unsigned pi = inv_personal(mg_inv_no(p, s));
    for (unsigned i = 0; pi && i < 0x22; i++) {
        unsigned e = rd32(pi + 0xC + 4 * i), id = e ? rd32(e + 4) : 0, slot = 0;
        for (slot = 0; id && slot < (unsigned)PN_ITEMS && pn_items[slot].id != id; slot++) {}
        if (id && slot < (unsigned)PN_ITEMS) now[slot] += pn_items[slot].kind == PN_GUN ? 1 : (int)rd32(e + 0xC);
    }
    for (int k = 0; say && k < PN_ITEMS; k++)
        if (now[k] > g_db.count[s][k]) r2_event("%s recebeu %s (+%d)", pn_char_name(mg_char(p)), pn_items[k].name, now[k] - g_db.count[s][k]);
    memcpy(g_db.count[s], now, sizeof now);
}
_Static_assert(PN_ITEMS <= 64, "db_items counts per item of the table");

static void db_observe(void)
{
    int stuck = menu_unstuck_input();
    char key_name[8];
    menu_unstuck_name(key_name, sizeof key_name);
    if (stuck && !g_db.key) r2_event("Destravar apertado (%s ou controle)", key_name);
    g_db.key = stuck;
    int in = game_in_episode();
    unsigned area = in ? story_area_id() : 0;
    if (area != g_db.area) r2_event(area ? "Fase/área mudou: %u -> %u" : "Saiu do capítulo (área %u -> %u)", g_db.area, area);
    g_db.area = area;
    if (!in) return;
    int scene = w_demo_running() || sc_playing(0xFFFFFFFFu);
    if (scene != g_db.scene) r2_event(scene ? "Cena começou" : "Cena terminou");
    g_db.scene = scene;
    uint32_t t = GetTickCount();
    int items = t - g_db.items_t >= 1000;
    if (items) g_db.items_t = t;
    unsigned human = 0;
    for (int s = 0; s < 2; s++) {
        unsigned p = player_obj(s);
        if (!p) continue;
        int hp = (int)rd32(p + 0x1A08), down = !pn_alive(hp, rd32(p + 0x1A54)), fresh = p != g_db.obj[s];
        const char *who = pn_char_name(mg_char(p));
        if (!human && mg_human(rd32(p + 0x7920))) human = mg_char(p);
        if (fresh) g_db.obj[s] = p, g_db.obj_t[s] = t, g_db.hp[s] = hp, g_db.down[s] = down;
        if (down && !g_db.down[s]) r2_event("%s caiu (HP %d)", who, hp);
        else if (hp < g_db.hp[s] && t - g_db.hp_t[s] >= 1500) r2_event("%s levou dano: HP %d -> %d", who, g_db.hp[s], hp), g_db.hp_t[s] = t;
        g_db.down[s] = down, g_db.hp[s] = hp;
        if (items || fresh) db_items(s, p, t - g_db.obj_t[s] > 5000);   /* a load restores the inventory piece by piece */
    }
    if (human && g_db.chr_human && human != g_db.chr_human) r2_event("Personagem controlado: %s -> %s", pn_char_name(g_db.chr_human), pn_char_name(human));
    if (human) g_db.chr_human = human;
}

/* the last lines of the log, oldest first (the start of the buffer may be a cut line) */
static const char *db_log_tail(char *buf, size_t size)
{
    r2_log_flush();
    FILE *f = fopen(r2_log_path(), "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long len = ftell(f), from = len > (long)size - 1 ? len - ((long)size - 1) : 0;
    fseek(f, from, SEEK_SET);
    size_t n = fread(buf, 1, size - 1, f);
    fclose(f);
    buf[n] = 0;
    int lines = 0;
    for (size_t i = n; i-- > 0;)
        if (buf[i] == '\n' && ++lines > DB_TAIL_LINES) return buf + i + 1;
    char *first = from ? strchr(buf, '\n') : NULL;
    return first ? first + 1 : buf;
}

static int db_secrets(const char *out[12], char names[12][64])
{
    int n = 0;
    DWORD len = 64;
    if (GetEnvironmentVariableA("USERNAME", names[n], len)) n++;
    if (GetEnvironmentVariableA("COMPUTERNAME", names[n], len)) n++;
    snprintf(names[n++], 64, "%s", menu_player_name());
    snprintf(names[n++], 64, "%s", menu_host_address());
    for (int pid = 0; g_cs && pid < 4; pid++) {
        cs_player_info pi;
        if (cs_player(g_cs, pid, &pi)) snprintf(names[n++], 64, "%s", pi.name);
    }
    for (int i = 0; i < n; i++) out[i] = names[i];
    return n;
}

static void db_line(FILE *f, const char *line, const char *const *secrets, int n)
{
    char clean[1200];
    rp_scrub(line, clean, sizeof clean, secrets, n);
    fprintf(f, "%s\r\n", clean);
}

/* written beside and renamed; *file = its name */
static int db_report(const char *shot, char *file, size_t size)
{
    char dir[MAX_PATH], path[MAX_PATH * 2], tmp[MAX_PATH * 2 + 8];
    snprintf(dir, sizeof dir, "%s", d3d_shot_dir());
    char *cut = strrchr(dir, '\\');
    if (!cut) return 0;
    *cut = 0;
    CreateDirectoryA(dir, NULL);
    snprintf(cut, sizeof dir - (size_t)(cut - dir), "\\relatorios");
    CreateDirectoryA(dir, NULL);
    SYSTEMTIME t;
    GetLocalTime(&t);
    snprintf(file, size, "rev2_coop_especial_%04u%02u%02u-%02u%02u%02u.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    snprintf(path, sizeof path, "%s\\%s", dir, file);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    static char names[12][64];
    const char *secrets[12];
    int ns = db_secrets(secrets, names);
    char state[DB_LINES][96];
    int n = db_state(state);
    static rp_ring ring;
    r2_events_copy(&ring);
    fprintf(f, "\xEF\xBB\xBF==================================================\r\n  REV 2 UNIFIED - LOG ESPECIAL  %02u/%02u/%04u %02u:%02u:%02u\r\n==================================================\r\n", t.wDay, t.wMonth, t.wYear,
            t.wHour, t.wMinute, t.wSecond);
    fprintf(f, "Print sem painéis: %s\r\n\r\n--- ESTADO ---\r\n", shot);
    for (int i = 0; i < n; i++) db_line(f, state[i], secrets, ns);
    fprintf(f, "\r\n--- ÚLTIMOS %d ACONTECIMENTOS (o mais recente por último) ---\r\n", RP_EVENTS);
    for (int i = 0; rp_get(&ring, i); i++) db_line(f, rp_get(&ring, i), secrets, ns);
    if (!ring.count) fprintf(f, "(nenhum)\r\n");
    fprintf(f, "\r\n--- ÚLTIMAS %d LINHAS DO LOG ---\r\n", DB_TAIL_LINES);
    static char tail[DB_TAIL_BYTES];
    const char *p = db_log_tail(tail, sizeof tail);
    while (p && *p) {
        const char *end = strchr(p, '\n');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char line[1100];
        snprintf(line, sizeof line, "%.*s", (int)(len && p[len - 1] == '\r' ? len - 1 : len), p);
        db_line(f, line, secrets, ns);
        p = end ? end + 1 : NULL;
    }
    int ok = !ferror(f);
    ok = !fclose(f) && ok;
    if (ok) ok = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileA(tmp);
    return ok;
}

static void db_select(int row)
{
    if (row == DB_ROW_CLEAR) {
        r2_events_clear();
        snprintf(g_pn_status, sizeof g_pn_status, "Acontecimentos apagados");
    } else if (row == DB_ROW_SAVE) {
        char shot[40], file[80];
        d3d_request_clean_shot(shot, sizeof shot);
        w_vis_dump("special log");   /* world.inc: into the log first, the report takes its end */
        int ok = db_report(shot, file, sizeof file);
        if (ok) snprintf(g_pn_status, sizeof g_pn_status, "Salvo: rev2_coop\\relatorios\\%s", file);
        else snprintf(g_pn_status, sizeof g_pn_status, "Não foi possível salvar o log especial");
        r2_log(DB_LOG "special log %s %s, screenshot %s", ok ? "saved as" : "NOT saved", file, shot);
    }
}

static int db_rows(void)
{
    char state[DB_LINES][96];
    return DB_ROW_FIRST + db_state(state);
}

static void db_view(pn_view *v, int top)
{
    static rp_ring ring;
    char state[DB_LINES][96];
    int n = db_state(state);
    r2_events_copy(&ring);
    snprintf(v->title, sizeof v->title, "Rev 2 Unified: depuração");
    snprintf(v->target, sizeof v->target, "Acontecimentos guardados: %d", ring.count);
    snprintf(v->hint, sizeof v->hint, "Setas: navegar  |  Enter: confirmar  |  Esc: fechar  |  O log especial leva o estado, os últimos 10 acontecimentos, o fim do log e um print sem painéis.");
    for (int k = 0; k < v->nrows; k++) {
        int row = top + k;
        snprintf(v->rows[k].label, sizeof v->rows[k].label, "%s",
                 row == DB_ROW_SAVE ? "Salvar log especial" : row == DB_ROW_CLEAR ? "Limpar acontecimentos" : row - DB_ROW_FIRST < n ? state[row - DB_ROW_FIRST] : "");
    }
}
