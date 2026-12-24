/* Uncensored. The AU/NZ copy of the game hides three items through two bits of one number, the region word. The game makes the
   word from its param.json while it starts, so the code that stores it is changed before it runs: first of all, with the
   game stopped (uc_install). The word itself is never written: in a running game an item the player owns would lose its
   record, and what the start chose by the word stays as it is. uc_look only reads whether the code was in time.
   Included by vipatch.c. */
#ifndef LEONIDA_UNCENSORED_H
#define LEONIDA_UNCENSORED_H
#define UC_TITLE "PPSA38500"
#define UC_BLOCK 0x00040200u            /* bit 9: AU/NZ release, bit 18: the items are hidden */
static void safe_asked(void);           /* safe_start.h */
static const char *g_uc_off;            /* why its code is not in this game; NULL = it is */
static const char UC_SHOWN[] = "the items are not hidden in this game", UC_OTHER[] = "another mod's code is in its place";
/* in_at = since when the word is watched: our code is in, or another mod's, which may bring the items back too. 0 = it is not.
   before = the word at that moment: 0 proves that the game's own start had not run. word = as last seen, and since when */
static struct { int64_t in_at, word_at, next; uint32_t before, word; int put, said; } g_uc;

static int uc_here(void) { return !strcmp(g_gta_title, UC_TITLE); }
static int uc_wanted(void) { int i = cfg_index("Uncensored"); return i >= 0 && g_on[i] && uc_here(); }
static void uc_new_game(void) {
    memset(&g_uc, 0, sizeof g_uc);
    g_uc_off = uc_here() ? "the game could not be stopped" : "only the AU/NZ copy " UC_TITLE " hides the items";
}
/* The row is on, but this game hides the items, for whatever reason (the log has it). g_cfg, because a safe start clears g_on. */
static int uc_lost(void) {
    int i = cfg_index("Uncensored");
    return i >= 0 && g_cfg[i] && uc_here() && (g_uc.in_at ? (g_uc.word & UC_BLOCK) != 0 : g_uc_off != UC_SHOWN);
}
/* Said by itself and early, so that the player can close the game before it loads a save. Returns 1 = said. */
static int uc_tell(void) {
    if (!uc_lost()) return 0;
    notify("Uncensored is not on this time, and a save you load now loses its items. Close GTA now and start it again. If this "
           "comes back, see payload.log.");
    return 1;
}
/* called right after the game appeared, with the game stopped (SIGSTOP); resumes it briefly while its code loads */
static void uc_install(pid_t pid, uint64_t base) {
    const struct pgroup *g = &GROUPS[cfg_index("Uncensored")];
    uint64_t code = 0; uint32_t w = 0;
    for (int t = 0; t < 600; t++) {                            /* the word is in the zeroed data, which may be there later than the code */
        if (proc_cr3(pid) != g_cr3) return;
        if (!phys_rw(base + gUC[0].rva, &code, sizeof code, 0) && code && !phys_rw(base + REGION_WORD, &w, 4, 0)) break;
        kill(pid, SIGCONT); usleep(5000); kill(pid, SIGSTOP);
    }
    usleep(10000);                                             /* a moment for every thread to reach the stop */
    if (proc_cr3(pid) != g_cr3) return;
    int st = code ? group_state(base, g) : S_FAIL;
    if (st == S_FAIL || phys_rw(base + REGION_WORD, &w, 4, 0)) { g_uc_off = "its place could not be read"; return; }
    if (st != S_DONE && w && !(w & UC_BLOCK)) { g_uc_off = UC_SHOWN; return; }
    if (st == S_ORIG && w && (w & UC_BLOCK) != UC_BLOCK) { g_uc_off = "the region word is not the one of this copy"; return; }
    if (st == S_ORIG && g_late) { g_uc_off = HZ_LATE; return; }
    if (st == S_ORIG && apply_group(base, g)) { g_uc_off = "its code could not be written"; return; }
    g_uc_off = st == S_MIXED ? UC_OTHER : NULL;                /* VI-Patch's bytes bring the items back as well: uc_look sees it by the word */
    g_uc.in_at = g_uc.word_at = now_ms();
    g_uc.before = g_uc.word = w;
    g_uc.put = st == S_ORIG;
    if (st != S_MIXED)
        lg("%s: %s, %lld ms after GTA started; title %s, region word 0x%x%s", g->name, st == S_DONE ? "already in place" : "applied, first of all",
           (long long)gta_age_ms(), g_gta_title, w, w ? "" : " (the game has not set it yet)");
}
/* every 50 ms until the word is set and told, then once a second for the CHECK lines */
static void uc_look(void) {
    char what[128];
    uint32_t w = 0;
    if (!g_uc.in_at) return;
    int64_t t = now_ms();
    if (t < g_uc.next || phys_rw(g_base + REGION_WORD, &w, 4, 0)) return;
    if (w != g_uc.word) { g_uc.word = w; g_uc.word_at = t; g_uc.said = 0; }
    int ok = !w ? CHECK_WAITS : w & UC_BLOCK ? CHECK_WRONG : CHECK_OK;
    if (!w) snprintf(what, sizeof what, "the game has not set it yet");
    else if (g_uc_off) snprintf(what, sizeof what, "%s", ok == CHECK_OK ? UC_SHOWN : "the items are hidden");
    else snprintf(what, sizeof what, "%s (it was 0x%x when %s)", ok == CHECK_OK ? "in time" : "TOO LATE, the game had run its own code before",
                  g_uc.before, g_uc.put ? "the code went in" : "Leonida looked first");
    check_value("Uncensored", ok, "title %s, region word 0x%x, %s", g_gta_title, w, what);
    if (g_uc.said) {
        if (w) g_uc.next = t + 1000;
        if (ok == CHECK_OK) {                                  /* the baggie's animation and its picture are not in this copy */
            baggie_tick();
            if (!own_gone(g_pid)) bagpic_tick();
            if (!own_gone(g_pid)) sp_tick();
            own_gone(g_pid);                                   /* game_loop leaves its turn when the game closed in here */
        }
        return;
    }
    if (t - g_uc.in_at < 1000 || t - g_uc.word_at < 1000) return;   /* the game writes it in two steps: told once it stays */
    g_uc.said = 1;
    lg("Uncensored: title %s, region word 0x%x, %s", g_gta_title, w, what);
    if (g_uc_off && ok == CHECK_OK) g_uc_off = UC_SHOWN;
    if (ok == CHECK_WRONG && uc_tell()) safe_asked();
}
/* the game is gone */
static void uc_end(void) {
    if (g_uc.in_at && !g_uc.said) lg("Uncensored: the game ended before its region word stood for a second; last seen 0x%x", g_uc.word);
}
#endif
