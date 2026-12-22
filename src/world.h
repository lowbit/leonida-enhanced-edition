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
static void world_new_game(void) {
    rf_reset(); g_rf_nundo = 0;
    se_reset();
    wf_reset();
    world_reset();
    memset(g_wc_row, 0, sizeof g_wc_row);
    ws_reset();
}
/* What the world options have in the game, for the CHECK lines; once a second, read only. */
static void world_check(void) {
    const struct wf_sample *w = &g_wf.prev;
    int32_t pin = -1;
    unsigned held = 0;
    if (g_wf.have) check_value("Weather fix", w->step >= WF_STEPS || w->cycle_name == wf_story[w->step].cycle || w->offset,
                               "season %u/%u %08x, story %s, day offset %d, pin %d", w->active.set, w->active.cycle, w->cycle_name,
                               w->step < WF_STEPS ? wf_story[w->step].name : "unknown", w->offset, w->pin);
    else check_value("Weather fix", 0, "no clock, story and season read yet");
    if (g_rf_reported == 3) {
        for (unsigned i = 0; i < g_rf_nundo; i++) {
            uint64_t p = 0;
            held += !phys_rw(g_rf_undo[i].at, &p, 8, 0) && p == g_rf_undo[i].ours;
        }
        check_value("Rain fix", held == g_rf_nundo, "%u of the %u weather types this run changed hold our cloud", held, g_rf_nundo);
    } else check_value("Rain fix", 0, "weather tables not there yet");
    check_value("Water sun fix", g_ws_done, "%d shader place(s), search %d", g_ws_n, g_ws_tries);
    if (g_wr_row.used < 18 && !phys_rw(g_base + WF_PINNED, &pin, 4, 0))
        check_value("Weather", !g_wr_row.used || g_wr_busy || (pin >= 0 && pin == wr_owned()), "%s, pin %d%s", WR_NAME[g_wr_row.used], pin,
                    g_wr_busy ? ", the game sets its own now" : "");
    if (g_wr_row.used != g_wc_row[0] && g_wr_row.used < 18) check_row("Weather", WR_NAME[g_wc_row[0] = g_wr_row.used]);
    if (g_td_row.used != g_wc_row[1]) {
        char b[12];
        snprintf(b, sizeof b, "%u", g_wc_row[1] = g_td_row.used);
        check_row("Time of Day", b);
    }
}
#endif
