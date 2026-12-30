/* One line about the connection every 5 s of play, to compare tests (netstat_logic.h). It only reads: nothing that is sent changes. */
static ns_gap g_ns_enemies;

static void ns_enemy_batch(void) { ns_arrived(&g_ns_enemies, GetTickCount()); }

static void ns_frame(void)
{
    static ns_count was;
    static unsigned from;
    unsigned now = GetTickCount();
    if (!g_cs || !cs_active(g_cs) || cs_phase(g_cs) != CP_PHASE_PLAYING) {
        from = 0;
        return;
    }
    cs_stats st;
    if (from && now - from < NS_EVERY_MS) return;
    cs_get_stats(g_cs, &st);
    ns_count is = {st.rx_state, st.rx_gap, st.rx_expired, st.rx_event, st.ev_skipped, st.rx_bad};
    if (from) {
        int rtt = -1;
        cs_player_info pi;
        for (int pid = 0; pid < 4; pid++)
            if (pid != cs_pid(g_cs) && cs_player(g_cs, pid, &pi) && pi.connected) rtt = pi.rtt_ms;
        ns_link l;
        cst_real_link(&l);
        char line[500];
        ns_line(line, sizeof line, cn_backend_name(cs_transport(g_cs)), rtt, &l, &is, &was, &g_ns_enemies, now, now - from);
        r2_log("%s", line);
    }
    was = is, from = now ? now : 1;
    g_ns_enemies.n = g_ns_enemies.worst = 0;
}
