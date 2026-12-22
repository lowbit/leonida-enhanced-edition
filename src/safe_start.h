/* Safe start, for a version of the game we cannot run ourselves. A mark is written before the first patch and taken away
   after SAFE_PLAY_S seconds of play. Still there at the next start of the game = that start did not get that far: only the
   LEONIDA tab and the Close game fix go in (without it this version hangs at Close Game), and the player is told. Such a
   start leaves no mark, so a game that was only closed early costs one start, however early the next ones are closed.
   settings.txt stays as it is. Included by vipatch.c. */
#ifndef LEONIDA_SAFE_START_H
#define LEONIDA_SAFE_START_H
#define SAFE_FILE   DIR_ "/starting.txt"
#define SAFE_PLAY_S 90
#define SAFE_LONG_MS 900000             /* the same without a player seen: the game runs, so the start was not the problem */
static int g_marked;                    /* the mark of this game is on the disk */

static int64_t safe_game_start(void) { return (int64_t)time(NULL) - gta_age_ms() / 1000; }   /* the game's start, seconds since 1970 */
static int safe_unmark(void) {          /* a mark that cannot be deleted is emptied: an empty one is none */
    if (!unlink(SAFE_FILE)) return 0;
    FILE *f = fopen(SAFE_FILE, "w");
    return !f || fclose(f);
}
static void safe_begin(void) {
    long long then = 0; int found = 0;
    int64_t start = safe_game_start();
    g_only_tab = g_marked = 0;
    FILE *f = fopen(SAFE_FILE, "r");
    if (f) { found = fscanf(f, "%lld", &then) == 1; fclose(f); }
    if (found && g_found_running && then >= start - 5 && then <= start + 5) {   /* the payload was started again, not the game */
        g_marked = 1;
        lg("Safe start: the mark is this game's own");
        return;
    }
    if (found) {
        int r = safe_unmark(), tab = cfg_index("Unlock hidden settings"), close = cfg_index("Close game fix");
        g_only_tab = 1;
        for (int i = 0; i < N_GROUPS; i++) if (i != tab && i != close) g_on[i] = 0;
        lg("Safe start: the last start did not reach %d s of play: only the LEONIDA tab and the Close game fix this time, mark %s",
           SAFE_PLAY_S, r ? "NOT removed" : "removed");
        notify("GTA VI ended soon after its last start, so this time only the LEONIDA tab and the Close game fix are in. "
               "The next start has all your options again.");
        return;
    }
    if ((f = fopen(SAFE_FILE, "w"))) {
        int r = fprintf(f, "%lld\nGTA VI was started and had not run for %d s yet.\n", (long long)start, SAFE_PLAY_S) < 0;
        r |= fflush(f) || fsync(fileno(f));
        g_marked = !(fclose(f) || r);
    }
    if (!g_marked) lg("Safe start: " SAFE_FILE " NOT written: a crash in this game is not noticed at the next start");
}
static void safe_tick(void) {
    if (!g_marked || (g_play_s < SAFE_PLAY_S && gta_age_ms() < SAFE_LONG_MS)) return;
    g_marked = 0;
    int r = safe_unmark();
    lg("Safe start: %ld s of play, mark %s", g_play_s, r ? "NOT removed" : "removed");
}
#endif
