/* Home-screen tile for the web settings page, and starting GTA VI from the page. Payload only (included by
   webui_server.h). The tile is a "web link" app like Payload Manager's (src/app_installer.c there): a folder
   /user/app/<id>/sce_sys with param.json (deeplinkUri = this page) and icon0.png, registered with libSceAppInstUtil.
   No helper process. Calls that may be missing on some firmware are looked up at run time (a linked import the
   firmware does not export stops the whole payload from loading). */
#ifndef WEBUI_SHORTCUT_H
#define WEBUI_SHORTCUT_H
#include <stdint.h>
#include <sys/stat.h>
#include "webui_icon.h"    /* webui_icon0_png[], webui_icon0_png_len (xxd -i of webui/icon0.png, made by the Makefile) */

#define WU_TILE_ID   "LNDA01986"
#define WU_TILE_DIR  "/user/app/" WU_TILE_ID
#define WU_TILE_SYS  WU_TILE_DIR "/sce_sys"
#define WU_GAME_ID   "PPSA38500"

typedef struct { uint32_t sz, user_id, app_opt; uint64_t crash_report; uint32_t check_flag; } wu_lnc_param_t;

/* The sce* service libraries are NOT linked (no DT_NEEDED, no imports): when the SDK loader can't load a NEEDED library
   or resolve an import the payload dies before main() without a word. They are loaded and looked up here, at
   run time, after the log is open; every failure is logged and the feature reports it instead. */
/* Libraries: copied from Transmission-PS5 src/manager/syssvc.cc:191-224 (works on this console, main process): dlopen()
   with RTLD_LAZY in the order libSceIpmi -> libSceUserService -> libSceSystemService, from a worker thread, then dlsym()
   over the handles, newest first. libSceAppInstUtil is appended last in the same loop. Deviation from Payload Manager
   (which links -lSceUserService -lSceSystemService -lSceAppInstUtil): linked sce libraries make the payload die before
   main() on this firmware, so the run-time path of Transmission's main process is used instead. Every step is logged before/after. */
#include <dlfcn.h>
static const char *const wu_libs[4] = { "libSceIpmi.sprx", "libSceUserService.sprx", "libSceSystemService.sprx", "libSceAppInstUtil.sprx" };
static void *wu_h[4];
static int wu_loaded;
static pthread_mutex_t wu_lib_mx = PTHREAD_MUTEX_INITIALIZER;
static void wu_load_libs(void) {
    pthread_mutex_lock(&wu_lib_mx);
    if (!wu_loaded) {
        for (int i = 0; i < 4; ++i) {                                     /* syssvc.cc:193-206 */
            lg("webui: dlopen(%s) ...", wu_libs[i]);
            wu_h[i] = dlopen(wu_libs[i], RTLD_LAZY);
            if (wu_h[i] == NULL) { const char *e = dlerror(); lg("webui: dlopen(%s) failed: %s", wu_libs[i], e ? e : "?"); }
            else lg("webui: dlopen(%s) -> %p", wu_libs[i], wu_h[i]);
        }
        wu_loaded = 1;
    }
    pthread_mutex_unlock(&wu_lib_mx);
}
static void *wu_sym(const char *lib, const char *name, int by_nid) {
    (void)lib; void *p = NULL;
    wu_load_libs();
    lg("webui: dlsym(%s) ...", name);
    if (!by_nid) {
        for (int i = 3; i >= 0 && !p; --i) if (wu_h[i] != NULL) p = dlsym(wu_h[i], name);   /* syssvc.cc:212-224 */
    } else {   /* NID lookup verbatim from ps5-payload-manager src/app_installer.c:77-83 */
        uint32_t handle;
        if (!kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &handle)) p = (void *)kernel_dynlib_resolve(-1, handle, name);
    }
    lg("webui: dlsym(%s) -> %s", name, p ? "ok" : "not found");
    return p;
}
#define WU_FN(var, type, lib, name) __typeof__((type)0) var = (type)wu_sym(lib, name, 0)
#define WU_AIU "libSceAppInstUtil.sprx"
#define WU_US  "libSceUserService.sprx"
#define WU_SS  "libSceSystemService.sprx"

static const char WU_PARAM_JSON[] =
    "{\n  \"titleId\": \"" WU_TILE_ID "\",\n  \"applicationCategoryType\": 65536,\n"
    "  \"deeplinkUri\": \"http://127.0.0.1:1986/\",\n"
    "  \"localizedParameters\": {\n    \"defaultLanguage\": \"en-US\",\n"
    "    \"en-US\": { \"titleName\": \"Leonida Enhanced Edition\" }\n  }\n}\n";

#define WU_SC_STATE "/data/leonida-ee/shortcut.state"   /* "attempt <time>", "ok", "error <text>" or "removed" */
static volatile long wu_sc_busy;   /* time() an install/remove started, 0 = none; older than 60 s = hung (watchdog) */
static int wu_sc_is_busy(void) { long b = wu_sc_busy; return b && (long)time(NULL) - b < 60; }
static int wu_file_same(const char *path, const void *d, size_t n) {
    static unsigned char buf[16384]; struct stat st;
    if (stat(path, &st) || (size_t)st.st_size != n || n > sizeof buf) return 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int same = fread(buf, 1, n, f) == n && !memcmp(buf, d, n);
    fclose(f);
    return same;
}
static void wu_sc_state(const char *fmt, const char *arg) {   /* fmt has one %s */
    FILE *f = fopen(WU_SC_STATE ".tmp", "w");
    if (!f) return;
    fprintf(f, fmt, arg); fputc('\n', f);
    if (!fclose(f)) rename(WU_SC_STATE ".tmp", WU_SC_STATE);
}
static void wu_sc_state_read(char *out, size_t cap) {
    out[0] = 0;
    FILE *f = fopen(WU_SC_STATE, "r");
    if (!f) return;
    if (!fgets(out, (int)cap, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
}
/* installed = the registration answered ok (marker) and the folder is there; like Transmission's marker check: the
   param.json alone is written before the registration and does not prove it */
static int wu_shortcut_installed(void) {
    struct stat st; char s[96];
    if (stat(WU_TILE_SYS "/param.json", &st)) return 0;
    wu_sc_state_read(s, sizeof s);
    return !strcmp(s, "ok");
}

static int wu_write_file(const char *path, const void *d, size_t n) {
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    int ok = fwrite(d, 1, n, f) == n;
    return !fclose(f) && ok ? 0 : -1;
}

/* 0 = ok; otherwise err[] says what failed */
static void wu_aiu_term(void) {
    WU_FN(term, int (*)(void), WU_AIU, "sceAppInstUtilTerminate");
    if (term) { lg("webui: shortcut: sceAppInstUtilTerminate ..."); lg("webui: shortcut: sceAppInstUtilTerminate -> 0x%08X", (unsigned)term()); }
}
static int wu_shortcut_install_(char *err, size_t cap) {
    /* as Payload Manager: the user service is initialised first (priority 256), "already initialised" is fine */
    WU_FN(us_init, int (*)(void *), WU_US, "sceUserServiceInitialize");
    if (us_init) { int prio = 256; lg("webui: shortcut: sceUserServiceInitialize ...");
                   lg("webui: shortcut: sceUserServiceInitialize -> 0x%08X", (unsigned)us_init(&prio)); }
    WU_FN(init, int (*)(void), WU_AIU, "sceAppInstUtilInitialize");
    WU_FN(all, int (*)(void *), WU_AIU, "sceAppInstUtilAppInstallAll");
    if (!init) { snprintf(err, cap, "libSceAppInstUtil not available"); return -1; }
    lg("webui: shortcut: sceAppInstUtilInitialize ...");
    int rc = init();
    lg("webui: shortcut: sceAppInstUtilInitialize -> 0x%08X", (unsigned)rc);
    if (rc) { snprintf(err, cap, "AppInstUtil init 0x%08X", (unsigned)rc); return -1; }
    mkdir("/user/app", 0755); mkdir(WU_TILE_DIR, 0755); mkdir(WU_TILE_SYS, 0755);
    if (wu_write_file(WU_TILE_SYS "/param.json", WU_PARAM_JSON, sizeof WU_PARAM_JSON - 1) ||
        wu_write_file(WU_TILE_SYS "/icon0.png", webui_icon0_png, webui_icon0_png_len)) {
        snprintf(err, cap, "write " WU_TILE_SYS " (errno %d)", errno); wu_aiu_term(); return -1;
    }
    /* Wudg3Xe3heE = sceAppInstUtilAppInstallTitleDir: only this folder; without it every app is installed again */
    /* install_app(), ps5-payload-manager src/app_installer.c:74-90: TitleDir by NID, else InstallAll */
    int (*dir)(const char *, const char *, void *) = wu_sym(WU_AIU, "Wudg3Xe3heE", 1);
    lg("webui: shortcut %s: installing (%s)", WU_TILE_ID, dir ? "title dir" : "install all");
    if (!dir && !all) { snprintf(err, cap, "no AppInstUtil install function"); wu_aiu_term(); return -1; }
    lg("webui: shortcut: mkdir/write done, calling install ...");
    rc = dir ? dir(WU_TILE_ID, "/user/app/", NULL) : all(NULL);
    lg("webui: shortcut %s: install -> 0x%08X", WU_TILE_ID, (unsigned)rc);
    wu_aiu_term();
    if (rc) { snprintf(err, cap, "install 0x%08X", (unsigned)rc); return -1; }
    return 0;
}
static int wu_shortcut_install(char *err, size_t cap) {
    char t[24]; snprintf(t, sizeof t, "%ld", (long)time(NULL));
    wu_sc_state("attempt %s", t);              /* stays when AppInstUtil hangs: the next start does not try again */
    int rc = wu_shortcut_install_(err, cap);
    if (rc) wu_sc_state("error %s", err); else wu_sc_state("%s", "ok");
    return rc;
}

static int wu_shortcut_remove(char *err, size_t cap) {
    WU_FN(init, int (*)(void), WU_AIU, "sceAppInstUtilInitialize");
    WU_FN(unin, int (*)(const char *), WU_AIU, "sceAppInstUtilAppUnInstall");
    if (!init || !unin) { snprintf(err, cap, "libSceAppInstUtil not available"); return -1; }
    int rc = init();
    if (rc) { snprintf(err, cap, "AppInstUtil init 0x%08X", (unsigned)rc); return -1; }
    rc = unin(WU_TILE_ID);
    lg("webui: shortcut %s: uninstall rc 0x%08X", WU_TILE_ID, (unsigned)rc);
    wu_aiu_term();
    wu_sc_state("%s", "removed");              /* removed by hand: no automatic install on the next start */
    unlink(WU_TILE_SYS "/param.json"); unlink(WU_TILE_SYS "/icon0.png");   /* uninstall usually removed them already */
    rmdir(WU_TILE_SYS); rmdir(WU_TILE_DIR);
    if (wu_shortcut_installed()) { snprintf(err, cap, "uninstall 0x%08X", (unsigned)rc); return -1; }
    return 0;
}

static int wu_valid_app_id(int id) { return id != 0 && id != -1 && !((uint32_t)id & 0x80000000u); }

/* 1 when GTA VI runs: the launcher's app id for it, else what main() knows */
static int wu_game_running(void) {
    int (*get)(const char *) = wu_sym(WU_SS, "sceLncUtilGetAppId", 0);
    if (get && wu_valid_app_id(get(WU_GAME_ID))) return 1;
    return g_game_running;
}

/* 0 = started; 1 = already running; -1 = failed (err) */
static int wu_launch_game(char *err, size_t cap) {
    if (wu_game_running()) return 1;
    WU_FN(us_init, int (*)(void *), WU_US, "sceUserServiceInitialize");
    WU_FN(fg_user, int (*)(int *), WU_US, "sceUserServiceGetForegroundUser");
    WU_FN(launch, int (*)(const char *, const char *[], wu_lnc_param_t *), WU_SS, "sceLncUtilLaunchApp");
    if (!us_init || !fg_user || !launch) { snprintf(err, cap, "libSceUserService/libSceSystemService not available"); return -1; }
    us_init(NULL);                                        /* "already initialised" is fine */
    int (*lnc_init)(void) = wu_sym(WU_SS, "sceLncUtilInitialize", 0);
    if (lnc_init) lnc_init();
    int user = 0, rc = fg_user(&user);
    if (rc) { snprintf(err, cap, "no foreground user 0x%08X", (unsigned)rc); return -1; }
    wu_lnc_param_t p; memset(&p, 0, sizeof p);
    p.sz = sizeof p; p.user_id = (uint32_t)user;
    rc = launch(WU_GAME_ID, NULL, &p);
    lg("webui: launch %s for user %d -> 0x%08X", WU_GAME_ID, user, (unsigned)rc);
    if ((uint32_t)rc & 0x80000000u) { snprintf(err, cap, "launch 0x%08X", (unsigned)rc); return -1; }
    return 0;
}
/* once at payload start, in its own thread (AppInstUtil can hang: then only this thread waits).
   T7 console test: the automatic install did not happen and the web button was needed. The old rule skipped the
   automatic install whenever shortcut.state existed at all, so a state left by an earlier build ("error ...", a hung
   "attempt ...") or an install tried too early after boot blocked it for good. Now: skipped only when the shortcut is
   in place and unchanged ("ok" + same files + param.json there) or when the user removed it with the web button
   ("removed"). Anything else is installed, with up to 3 tries 15 s apart (AppInstUtil may not be ready yet when
   autoload runs the payload right after boot). "uninstalled" (the payload was deleted in Payload Manager, see
   wu_pm_watch) is installed again on the next start. */
static void *wu_sc_auto_thread(void *a) {
    (void)a; char st[96], err[96] = "";
    wu_sc_state_read(st, sizeof st);
    int fresh = wu_file_same(WU_TILE_SYS "/param.json", WU_PARAM_JSON, sizeof WU_PARAM_JSON - 1) &&
                wu_file_same(WU_TILE_SYS "/icon0.png", webui_icon0_png, webui_icon0_png_len);
    lg("webui: shortcut: auto check: shortcut.state \"%s\", files %s", st, fresh ? "in place" : "missing or different");
    if ((!strcmp(st, "ok") && fresh) || !strcmp(st, "removed")) {
        lg("webui: shortcut: auto install skipped (%s)", !strcmp(st, "removed") ? "removed with the web button" : "already installed");
        wu_sc_busy = 0; return NULL;
    }
    int rc = -1;
    for (int t = 1; t <= 3 && rc; t++) {
        if (t > 1) { lg("webui: shortcut: auto install: try %d in 15 s", t); wu_sc_busy = 0; sleep(15);
                     if (wu_sc_is_busy() || wu_shortcut_installed()) { lg("webui: shortcut: auto install: done meanwhile from the page"); return NULL; } }
        wu_sc_busy = (long)time(NULL);
        lg("webui: shortcut: auto install starts (try %d, state \"%s\")", t, st);
        err[0] = 0;
        rc = wu_shortcut_install(err, sizeof err);
        lg("webui: shortcut: auto install try %d -> %s%s", t, rc ? "failed: " : "ok", rc ? err : "");
    }
    wu_sc_busy = 0;
    if (rc) notify("home screen shortcut NOT installed: %s (use the web page button)", err);
    else notify("home screen shortcut installed (Leonida Enhanced Edition tile)");
    return NULL;
}
static void wu_shortcut_auto(void) {
    pthread_t t; wu_sc_busy = (long)time(NULL);
    int rc = pthread_create(&t, NULL, wu_sc_auto_thread, NULL);
    if (rc) { wu_sc_busy = 0; lg("webui: shortcut: auto install thread not started (%d)", rc); }
    else pthread_detach(t);
}
#endif
