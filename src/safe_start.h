/* Safe start, for a version of the game we cannot run ourselves. A mark is written before the first patch and taken away
   after SAFE_PLAY_S seconds of play, or when the game was closed before that. Still there at the next start of the game = that start
   crashed, or nobody saw its end (the console went off): only the LEONIDA tab and the Close game fix go in, also when settings.txt has
   them off (the tab is the way to switch the bad option off, and without the fix this version hangs at Close Game), and the player is
   told. Such a start leaves no mark, so everything is back at the one after it. settings.txt stays as it is. Included by vipatch.c. */
#ifndef LEONIDA_SAFE_START_H
#define LEONIDA_SAFE_START_H
#define SAFE_FILE   DIR_ "/starting.txt"
#define SAFE_PLAY_S 90
#define SAFE_LONG_MS 300000             /* the same without a player seen (main menu): the game runs, so the start was not the problem */
static int g_marked;                    /* the mark of this game is on the disk */
static pid_t g_left_game;               /* run_game left this game, and it is still there: it comes again, with its mark, or as the safe start it was */
static pid_t g_safe_game;               /* the game that is a safe start: g_only_tab stays set when it has ended */

static int64_t safe_game_start(void) { return (int64_t)time(NULL) - gta_age_ms() / 1000; }   /* the game's start, seconds since 1970 */
static int safe_unmark(void) {          /* a mark that cannot be deleted is emptied: an empty one is none */
    if (!unlink(SAFE_FILE)) return 0;
    FILE *f = fopen(SAFE_FILE, "w");
    return !f || fclose(f);
}
static void safe_mark(void) {
    FILE *f = fopen(SAFE_FILE, "w");
    g_marked = 0;
    if (f) {
        int r = fprintf(f, "%lld\nGTA VI was started and had not run for %d s yet.\n", (long long)safe_game_start(), SAFE_PLAY_S) < 0;
        r |= fflush(f) || fsync(fileno(f));
        g_marked = !(fclose(f) || r);
    }
    if (!g_marked) {                    /* the number may be in it all the same, and nobody would take it away */
        int r = safe_unmark();
        lg("Safe start: " SAFE_FILE " NOT written, %s: a crash in this game is not noticed at the next start", r ? "and NOT removed" : "removed");
    }
}
static void safe_only_tab(void) {
    int tab = cfg_index("Unlock hidden settings"), close = cfg_index("Close game fix");
    g_only_tab = 1;
    g_safe_game = g_pid;
    for (int i = 0; i < N_GROUPS; i++) g_on[i] = i == tab || i == close;
}
static void safe_begin(void) {
    long long then = 0; int found = 0;
    int64_t start = safe_game_start();
    int left = g_left_game == g_pid, same = g_found_running || left;   /* the payload was started again or left the game for a moment, not the game */
    g_left_game = 0;
    if (left && g_safe_game == g_pid) { /* this safe start goes on: it has no mark, and the player knows */
        safe_only_tab();
        lg("Safe start: still the same game: only the LEONIDA tab and the Close game fix");
        return;
    }
    g_only_tab = g_marked = g_safe_game = 0;
    FILE *f = fopen(SAFE_FILE, "r");
    if (f) { found = fscanf(f, "%lld", &then) == 1; fclose(f); }
    if (found && same && then >= start - 5 && then <= start + 5) {
        g_marked = 1;
        lg("Safe start: the mark is this game's own");
        return;
    }
    if (found) {
        int r = safe_unmark();
        safe_only_tab();
        lg("Safe start: the last start did not reach %d s of play and was not closed: only the LEONIDA tab and the Close game fix this time, mark %s",
           SAFE_PLAY_S, r ? "NOT removed" : "removed");
        notify("GTA VI crashed at its last start, or the console went off. This time only the LEONIDA tab and the Close Game Fix "
               "are on. Your options are back at the next start.");
        return;
    }
    safe_mark();
}
static void safe_tick(void) {
    if (!g_marked || (g_play_s < SAFE_PLAY_S && gta_age_ms() < SAFE_LONG_MS)) return;
    g_marked = 0;
    int r = safe_unmark();
    lg("Safe start: %ld s of play, mark %s", g_play_s, r ? "NOT removed" : "removed");
}
static void safe_end(int how) {         /* the game is gone; how: game_end.h */
    if (!g_marked) return;
    g_marked = 0;
    if (how == END_CLOSED) lg("Safe start: closed before %d s of play, mark %s", SAFE_PLAY_S, safe_unmark() ? "NOT removed" : "removed");
    else lg("Safe start: this game did not reach %d s of play, so the next start is a safe one", SAFE_PLAY_S);
}
#endif
