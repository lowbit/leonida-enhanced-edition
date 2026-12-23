/* Safe start, for a version of the game we cannot run ourselves. A mark is written before the first patch and taken away
   after SAFE_PLAY_S seconds of play. Still there at the next start of the game = that start did not get that far: only the
   LEONIDA tab and the Close game fix go in, also when settings.txt has them off (the tab is the way to switch the bad option
   off, and without the fix this version hangs at Close Game), and the player is told. Such a
   start leaves no mark, so a game that was only closed early costs one start, however early the next ones are closed.
   Uncensored may ask the player to close the game at once (uc_tell). Such a game has not failed, but the payload cannot see why a
   game is gone. So its early end is forgiven when it lived SAFE_ASKED_MS after the message, which a crash of what just went in
   mostly does not and a player closing it does, and once only: the game after it has to reach its 90 s, or a safe start follows.
   settings.txt stays as it is. Included by vipatch.c. */
#ifndef LEONIDA_SAFE_START_H
#define LEONIDA_SAFE_START_H
#define SAFE_FILE   DIR_ "/starting.txt"
#define SAFE_PLAY_S 90
#define SAFE_LONG_MS 300000             /* the same without a player seen (main menu): the game runs, so the start was not the problem */
#define SAFE_ASKED_MS 5000
static int g_marked;                    /* the mark of this game is on the disk */
static int g_asked;                     /* and says 1: the player was asked to close this game, 2: the one before it was forgiven for that */
static int64_t g_asked_at;              /* when the player was asked, until that is in the mark */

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
        char asked[8] = "";
        if (g_asked) snprintf(asked, sizeof asked, " %d", g_asked);
        int r = fprintf(f, "%lld%s\nGTA VI was started and had not run for %d s yet.\n", (long long)safe_game_start(), asked, SAFE_PLAY_S) < 0;
        r |= fflush(f) || fsync(fileno(f));
        g_marked = !(fclose(f) || r);
    }
    if (!g_marked) {                    /* the number may be in it all the same, and nobody would take it away */
        int r = safe_unmark();
        lg("Safe start: " SAFE_FILE " NOT written, %s: a crash in this game is not noticed at the next start", r ? "and NOT removed" : "removed");
    }
}
static void safe_begin(void) {
    long long then = 0; int found = 0, asked = 0;
    int64_t start = safe_game_start();
    g_only_tab = g_marked = g_asked = 0; g_asked_at = 0;
    FILE *f = fopen(SAFE_FILE, "r");
    if (f) { found = fscanf(f, "%lld %d", &then, &asked) >= 1; fclose(f); }
    if (found && g_found_running && then >= start - 5 && then <= start + 5) {   /* the payload was started again, not the game */
        g_marked = 1; g_asked = asked;
        lg("Safe start: the mark is this game's own");
        return;
    }
    if (found && asked == 1) {
        g_asked = 2;
        lg("Safe start: the last game ended early, and the player had been asked to close it: everything goes in. If this one ends early too, a safe start follows");
    } else if (found) {
        int r = safe_unmark(), tab = cfg_index("Unlock hidden settings"), close = cfg_index("Close game fix");
        g_only_tab = 1;
        for (int i = 0; i < N_GROUPS; i++) g_on[i] = i == tab || i == close;
        lg("Safe start: the last start did not reach %d s of play: only the LEONIDA tab and the Close game fix this time, mark %s",
           SAFE_PLAY_S, r ? "NOT removed" : "removed");
        notify("the last start of GTA VI ended before %d seconds of play (a crash, or closed early). This time only the LEONIDA "
               "tab and the Close Game Fix are on. Your options are back at the next start.", SAFE_PLAY_S);
        return;
    }
    safe_mark();
}
static void safe_asked(void) { if (g_marked && !g_asked) g_asked_at = now_ms(); }
static void safe_asked_tick(void) {
    if (g_asked_at && now_ms() - g_asked_at >= SAFE_ASKED_MS) { g_asked_at = 0; g_asked = 1; safe_mark(); }
}
static void safe_tick(void) {
    safe_asked_tick();
    if (!g_marked || (g_play_s < SAFE_PLAY_S && gta_age_ms() < SAFE_LONG_MS)) return;
    g_marked = 0; g_asked_at = 0;
    int r = safe_unmark();
    lg("Safe start: %ld s of play, mark %s", g_play_s, r ? "NOT removed" : "removed");
}
#endif
