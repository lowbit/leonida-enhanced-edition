/* Weather fix, the season on a version whose own scripts can leave a wrong one standing (01.002.001). Our code in the
   game's weather update (gSE, asm/season.asm in the version's folder) sets it with the game's own switch. The payload puts
   that code in and out, logs what it did, and asks it to look again after a load: the code itself looks only when
   the story flags change, and a save of the same chapter can bring the wrong season back with the same flags.
   While the code is in (g_se_in) the payload never writes the season. If another mod has its place, the payload's own
   rule corrects the season as on the other versions. Included by weather_runtime.h. */
#ifndef LEONIDA_SEASON_H
#define LEONIDA_SEASON_H

#ifdef SE_KEY
struct se_key { uint8_t key, tries; uint16_t frames; uint32_t before; };   /* season.asm KEY */
_Static_assert(sizeof(struct se_key) == 8, "season code state");
static int g_se_ready;            /* this game had one complete, plausible sample of everything the code reads */
static int g_se_off, g_se_told;   /* its place is taken: not in this game; a failed switch was logged */
static struct se_key g_se_seen;
static void se_reset(void) {
    g_se_in = g_se_ready = g_se_off = g_se_told = 0;
    memset(&g_se_seen, 0, sizeof g_se_seen);
}
static void se_refused(const char *why) {
    g_se_in = 0; g_se_off = 1;
    lg("Weather fix: season code not in this game: %s. The payload corrects the season after a load or a new chapter", why);
}
/* Once a second: in while the fix is on, and out at once when another mod wrote over the cave. */
static void se_tick(int want) {
    if (WEATHER_OBSERVE || g_se_off) return;
    int cave = lines_state(&gSE[0], 1), site = lines_state(&gSE[1], 1);
    if (cave == S_FAIL || site == S_FAIL) return;
    g_se_in = cave == S_DONE && site == S_DONE;
    if (site == S_DONE && cave != S_DONE) {
        if (game_stop()) return;
        int bad = lines_write(&gSE[1], 1, 0);
        game_cont();
        if (!bad) se_refused("another mod wrote over it");
        return;
    }
    if (site == S_MIXED || cave == S_MIXED) { if (want) se_refused("another mod's code is in its place"); return; }
    if (g_se_in == want || (want && !g_se_ready)) return;
    if (want) {                                    /* its state: ours once the cave is in, free before that */
        uint64_t key = 0;
        if (cave == S_ORIG && cf_prd(NULL, g_base + SE_KEY, &key, sizeof key)) return;
        if (key) { se_refused("another mod uses its state"); return; }
        if (cave == S_DONE && cf_pwr(NULL, g_base + SE_KEY, &key, sizeof key)) return;
    }
    if (live_write(gSE, N_LINES(gSE), want)) {
        if (!g_se_told) lg("Weather fix: season code could not be switched %s (tried again)", want ? "on" : "off");
        g_se_told = 1;
        return;
    }
    g_se_in = want;
    memset(&g_se_seen, 0, sizeof g_se_seen);
    lg(want ? "Weather fix: season code in the game" : "Weather fix: season code out of the game");
}
/* What the code did since the last sample. It works within a frame, so the state line rarely shows the wrong season. */
static void se_sample(const struct wf_sample *w) {
    struct se_key k;
    g_se_ready = 1;
    if (!g_se_in || cf_prd(NULL, g_base + SE_KEY, &k, sizeof k)) return;
    int news = k.key && (k.key != g_se_seen.key || k.before != g_se_seen.before || k.frames > g_se_seen.frames);
    g_se_seen = k;
    if (!news || w->step >= WF_STEPS || k.key != (uint8_t)wf_story[w->step].cycle) return;
    lg("Weather fix: season code: the story has %s, the game had %08x: %s", wf_story[w->step].name, k.before,
       k.before == wf_story[w->step].cycle ? "right already" : wf_same(w->active, w->want) ? "put right" : "NOT put right");
}
/* A season outside the story's list is a mission's own: left alone, as the code does. */
static void se_again(const struct wf_sample *w) {
    uint32_t zero = 0;
    int story = 0;
    wf_applied(&g_wf, WF_SEASON);                  /* once per load */
    for (int i = 0; i < WF_STEPS; i++) story |= wf_story[i].cycle == w->cycle_name;
    if (!story) { lg("Weather fix: season %08x is none of the story's: left alone", w->cycle_name); return; }
    int bad = cf_pwr(NULL, g_base + SE_KEY, &zero, sizeof zero);
    lg("Weather fix: %02d:%02d wrong season after a load: season code %s", w->clock.hour, w->clock.minute,
       bad ? "could not be asked" : "asked to look again");
}
#else
static void se_reset(void) {}
static void se_tick(int want) { (void)want; }
static void se_sample(const struct wf_sample *w) { (void)w; }
static void se_again(const struct wf_sample *w) { (void)w; }
#endif
#endif
