/* Weather fix, Rain fix, Water sun fix and the World rows: the payload's side. Included by vipatch.c. */
#ifndef LEONIDA_WORLD_H
#define LEONIDA_WORLD_H

#include "weather_runtime.h"
#include "world_rows.h"
#include "water_sun.h"

static int64_t wf_latest_save(void) {   /* newest sdimg_SAVEDATASARC* mtime across all users, 0 if none */
    int64_t newest = 0;
    DIR *home = opendir("/user/home");
    if (!home) {
        if (!(g_wf_logged & 1)) lg("Weather fix: /user/home cannot be read, so saves are not seen (only the whole-day rule)");
        g_wf_logged |= 1;
        return 0;
    }
    for (struct dirent *u; (u = readdir(home));) {
        char dir[160], path[320];
        if (u->d_name[0] == '.') continue;
        snprintf(dir, sizeof dir, "/user/home/%s/savedata_prospero/%s", u->d_name, g_gta_title);
        DIR *d = opendir(dir);
        if (!d) continue;
        for (struct dirent *e; (e = readdir(d));) {
            struct stat st;
            if (strncmp(e->d_name, "sdimg_SAVEDATASARC", 18)) continue;
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            if (!stat(path, &st) && st.st_mtime > newest) newest = st.st_mtime;
        }
        closedir(d);
    }
    closedir(home);
    return newest;
}
static int wfr_get(void) { int i = cfg_index("Weather fix"); return i < 0 ? -1 : g_on[i]; }
static int wfr_set(int v) {
    int i = cfg_index("Weather fix");
    if (i < 0) return -1;
    if (v) wf_reset();                                     /* from scratch: the next sample counts as a load */
    g_on[i] = v;
    return 0;
}
static int rfr_get(void) { int i = cfg_index("Rain fix"); return i < 0 ? -1 : g_on[i]; }
static int rfr_set(int v) {
    int i = cfg_index("Rain fix");
    if (i < 0) return -1;
    g_on[i] = v;
    if (v) rf_reset(); else rf_undo();                     /* rf_undo logs what it could not put back */
    return 0;
}
static uint32_t g_wc_row[2];           /* world_check: the Weather and Time of Day rows as last seen */
static struct { int season_none, season, rain_tables, rain, weather; int64_t clock; } g_wc_late;   /* looks in a row (check_late); the game's clock then */
static void world_new_game(void) {
    rf_reset(); g_rf_nundo = 0;
    se_reset();
    wf_reset();
    world_reset();
    memset(g_wc_row, 0, sizeof g_wc_row);
    memset(&g_wc_late, 0, sizeof g_wc_late);
    ws_reset();
}
/* For the log: why another season than the story's is no fault now. NULL = the season is right, or nothing explains it. A
   correction needs one game minute after a load; WF_SLOW seconds without one is a fault. */
#define WF_SLOW 600
static const char *wf_why(const struct wf_state *s) {
    const struct wf_sample *w = &s->prev;
    int story = 0;
    if (w->step >= WF_STEPS || w->cycle_name == wf_story[w->step].cycle) return NULL;
    if (w->target >= 0) return "a script is changing the weather";
    if (w->hold) return "a script holds the weather for a while";
    if (w->pin >= 0) return "a script holds the weather";
    for (int i = 0; i < WF_STEPS; i++) story |= wf_story[i].cycle == w->cycle_name;
    if (!story) return "a season of its own, not one of the story's (a mission?)";
    if (!s->pending) return s->moved ? "the game changed it itself after the load (a mission?)" : NULL;
    if (!WF_IN_GAME && (w->offset || w->fraction != 0)) return "waits, the game has moved the day";
    return wf_seconds(&w->clock) - s->loaded_at < WF_SLOW ? "waits for one minute of game time after a load" : NULL;
}

/* What the world options have in the game, for the CHECK lines; once a second, read only. A state of normal play (a script's
   weather, a load, a search) is told as such, and is WRONG only when it lasts. */
static void season_check(int runs) {
    const struct wf_sample *w = &g_wf.prev;
    int late = check_late(&g_wc_late.season_none, wfr_get() == 1 && !g_wf.have, 60);
    if (!g_wf.have) { check_value("Weather fix", late ? CHECK_WRONG : CHECK_WAITS, "no clock, story and season read yet"); return; }
    const char *story = w->step < WF_STEPS ? wf_story[w->step].name : "unknown", *why = wf_why(&g_wf);
    int right = w->step >= WF_STEPS || w->cycle_name == wf_story[w->step].cycle;
    if (right || why || runs) check_late(&g_wc_late.season, !right && !why, 10);   /* wf_tick looks every 3 s: a season just put right shows then */
    late = g_wc_late.season > 10;
    if (!right && !why && !late) why = "put right in a moment";
    check_value("Weather fix", right ? CHECK_OK : why ? CHECK_WAITS : CHECK_WRONG, "season %u/%u %08x, story %s, day offset %d, pin %d%s%s",
                w->active.set, w->active.cycle, w->cycle_name, story, w->offset, w->pin, why ? ", not the story's season: " : "", why ? why : "");
}
static void rain_check(void) {
    unsigned held = 0, n = 0;
    int ready = g_rf_reported == 3, late = check_late(&g_wc_late.rain_tables, rfr_get() == 1 && !ready, 60);
    if (!ready) { check_value("Rain fix", late ? CHECK_WRONG : CHECK_WAITS, "weather tables not there yet"); return; }
    for (unsigned i = 0; i < g_rf_nundo; i++) {
        uint64_t p = 0;
        if (g_rf_undo[i].at - g_rf_key.types >= g_rf_key.nt * sizeof(struct rf_type)) continue;   /* in a table the game has left */
        n++;
        held += !phys_rw(g_rf_undo[i].at, &p, 8, 0) && p == g_rf_undo[i].ours;
    }
    int ok = held == n && !g_rf_left;
    late = check_late(&g_wc_late.rain, !ok, 20);               /* a load puts the game's values back, rain_tick ours within 10 s */
    char left[48] = "";
    if (g_rf_left) snprintf(left, sizeof left, ", %d could not be read or written", g_rf_left);
    if (!n && ok) check_value("Rain fix", CHECK_OK, "no weather type had to be changed by this run");
    else check_value("Rain fix", ok ? CHECK_OK : late ? CHECK_WRONG : CHECK_WAITS, "%u of the %u weather types this run changed hold our cloud%s%s",
                     held, n, left, ok || late ? "" : ", the rest is written again in a moment");
}
static void water_check(void) {
    if (g_ws_done) check_value("Water sun fix", CHECK_OK, "%d shader place(s), search %d", g_ws_n, g_ws_tries);
    else if (!g_own) check_value("Water sun fix", g_own_pending ? CHECK_WAITS : CHECK_WRONG, "its memory block is not made%s", g_own_pending ? " yet" : "");
    else if (g_ws_tries < WS_TELL) check_value("Water sun fix", CHECK_WAITS, "searching for the water shaders, %d search(es) done", g_ws_tries);
    else check_value("Water sun fix", CHECK_WRONG, "the water shaders it knows are not in this game, %d searches", g_ws_tries);
}
static void weather_check(int runs) {
    struct wr_box b;
    int32_t pin = -1;
    uint32_t used = g_wr_row.used;
    if (used >= 18 || phys_rw(g_base + WF_PINNED, &pin, 4, 0)) return;
    if (!used) { check_value("Weather", CHECK_OK, "%s, pin %d", WR_NAME[0], pin); return; }
    if (wr_box_read(&b)) return;
    int in = pin >= 0 && pin == (int)b.owned - 1 && !b.req;
    if (in || g_wr_busy || runs) check_late(&g_wc_late.weather, !in && !g_wr_busy, 10);
    int late = g_wc_late.weather > 10;
    check_value("Weather", g_wr_busy ? CHECK_WAITS : in ? CHECK_OK : late ? CHECK_WRONG : CHECK_WAITS, "%s, pin %d%s", WR_NAME[used], pin,
                g_wr_busy ? ", the game sets its own now" : in ? "" : b.req ? ", asked, the game has not taken it yet" : ", not in yet");
}
static void world_check(void) {
    struct wf_clock c;
    int runs = 0;                      /* the game's clock: in the pause menu nothing is taken or put right, that time does not count */
    if (!phys_rw(g_base + WF_CLOCK, &c, sizeof c, 0)) {
        int64_t clock = wf_seconds(&c);
        runs = clock != g_wc_late.clock;
        g_wc_late.clock = clock;
    }
    season_check(runs);
    rain_check();
    water_check();
    weather_check(runs);
    if (g_wr_row.used != g_wc_row[0] && g_wr_row.used < 18) check_row("Weather", WR_NAME[g_wc_row[0] = g_wr_row.used]);
    if (g_td_row.used != g_wc_row[1]) {
        char b[12];
        snprintf(b, sizeof b, "%u", g_wc_row[1] = g_td_row.used);
        check_row("Time of Day", b);
    }
}
#endif
