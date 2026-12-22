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
static void world_new_game(void) {
    rf_reset(); g_rf_nundo = 0;
    se_reset();
    wf_reset();
    world_reset();
    ws_reset();
}
#endif
