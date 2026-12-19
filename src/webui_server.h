/* Web settings UI: a tiny HTTP server on port WEBUI_PORT, one thread, one request at a time.
   GET /              -> the page (webui_gen.h, made by webui/gen_webui.py; gzip when WEBUI_HTML_GZ)
   GET /api/settings  -> {"version":..,"settings":[{"name":..,"value":0|1,"live":bool},..]}
   POST /api/settings -> body {"name":..,"value":0|1}: rewrites that line of settings.txt (temp file + rename).
                         While the game runs only names in WEBUI_LIVE may change; others -> 409 game_running.
   GET /api/status    -> {"version":..,"game_running":bool,"shortcut":bool,"ip":"..","port":1986}
   GET /api/files     -> {"store_lines":8,"store_line":120,"store":".."}
   POST /api/files    -> {"store":"text"} (store.txt); allowed while the game runs (live)
   Settings in WEBUI_INGAME (own ON/OFF row in Settings > LEONIDA) are not listed and POST answers 403 in_game.
   GET/POST /api/shortcut -> home-screen tile (webui_shortcut.h); POST /api/launch -> starts GTA VI (409 if running)
   Included by vipatch.c after load_config / cfg_index (uses GROUPS, g_on, CFG, VERSION, lg, notify). Never blocks the
   patch loop: every step is logged, the result is shown as a notification, a bind failure is retried in the thread. */
#ifndef WEBUI_SERVER_H
#define WEBUI_SERVER_H
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <ifaddrs.h>
#include <arpa/inet.h>
#include "webui_core.h"
#include "webui_gen.h"     /* WEBUI_HTML, WEBUI_LIVE[] / WEBUI_LIVE_N (settings that may change while the game runs) */

#define WEBUI_PORT 1986

static volatile int g_game_running;    /* set by main() around game_loop */
static pthread_mutex_t g_cfg_mu = PTHREAD_MUTEX_INITIALIZER;
#include "webui_shortcut.h"

static char wu_ip[48];
/* the console's LAN address (first IPv4 that is not loopback), "" when there is none */
static void wu_find_ip(void) {
    struct ifaddrs *ifs = NULL;
    wu_ip[0] = 0;
    if (getifaddrs(&ifs)) return;
    for (struct ifaddrs *i = ifs; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !strncmp(i->ifa_name, "lo", 2)) continue;
        if (inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, wu_ip, sizeof wu_ip)) break;
        wu_ip[0] = 0;
    }
    freeifaddrs(ifs);
}

static void wu_send_all(int c, const void *p, size_t n) {
    const char *b = p;
    while (n) { ssize_t w = send(c, b, n, 0); if (w <= 0) return; b += w; n -= (size_t)w; }
}
static void wu_reply(int c, int code, const char *ctype, const char *extra, const void *body, size_t n) {
    char h[320];
    const char *msg = code == 200 ? "OK" : code == 400 ? "Bad Request" : code == 403 ? "Forbidden" :
                      code == 404 ? "Not Found" : code == 409 ? "Conflict" : code == 413 ? "Payload Too Large" : "Internal Server Error";
    int hl = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n%s"
                      "Cache-Control: no-store\r\nConnection: close\r\n\r\n", code, msg, ctype, n, extra ? extra : "");
    wu_send_all(c, h, (size_t)hl);
    if (n) wu_send_all(c, body, n);
}
static void wu_json(int c, int code, const char *j) { wu_reply(c, code, "application/json", NULL, j, strlen(j)); }

static char wu_cfgbuf[16384], wu_outbuf[17000];   /* used only by the server thread, under g_cfg_mu */

static size_t wu_cfg_load(void) {
    size_t n = 0; FILE *f = fopen(CFG, "r");
    if (f) { n = fread(wu_cfgbuf, 1, sizeof wu_cfgbuf - 1, f); fclose(f); }
    wu_cfgbuf[n] = 0;
    return n;
}

static void wu_get_settings(int c) {
    enum { NG = sizeof GROUPS / sizeof GROUPS[0] };
    const char *names[NG]; int vals[NG], live[NG];
    pthread_mutex_lock(&g_cfg_mu);
    wu_cfg_load();
    int m = 0;
    for (int i = 0; i < NG; i++) {
        if (wu_is_live(GROUPS[i].name, WEBUI_INGAME, WEBUI_INGAME_N)) continue;   /* switched in the game: not here */
        names[m] = GROUPS[i].name;
        int v = wu_cfg_get(wu_cfgbuf, GROUPS[i].name);
        vals[m] = v < 0 ? GROUPS[i].def : v;
        live[m] = wu_is_live(GROUPS[i].name, WEBUI_LIVE, WEBUI_LIVE_N);
        m++;
    }
    int l = wu_settings_json(wu_outbuf, sizeof wu_outbuf, VERSION, names, vals, live, m);
    pthread_mutex_unlock(&g_cfg_mu);
    if (l < 0) wu_json(c, 500, "{\"ok\":false}");
    else wu_reply(c, 200, "application/json", NULL, wu_outbuf, (size_t)l);
}

static void wu_post_settings(int c, const struct wu_req *r) {
    char name[128]; int v, gi = -1;
    if (wu_parse_set(r->body, r->blen, name, sizeof name, &v)) { wu_json(c, 400, "{\"ok\":false,\"error\":\"bad body\"}"); return; }
    for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) gi = i;
    if (gi < 0) { wu_json(c, 400, "{\"ok\":false,\"error\":\"unknown name\"}"); return; }
    if (wu_is_live(name, WEBUI_INGAME, WEBUI_INGAME_N)) {   /* has its own row in Settings > LEONIDA: set it there */
        lg("webui: %s refused, it is switched in the game", name);
        wu_json(c, 403, "{\"ok\":false,\"error\":\"in_game\"}"); return;
    }
    int live = wu_is_live(name, WEBUI_LIVE, WEBUI_LIVE_N);
    if (!live && g_game_running) {                      /* applied at game start: change it with the game closed */
        lg("webui: %s refused, the game runs", name);
        wu_json(c, 409, "{\"ok\":false,\"error\":\"game_running\",\"live\":false}"); return;
    }
    pthread_mutex_lock(&g_cfg_mu);
    size_t n = wu_cfg_load();
    long o = wu_cfg_rewrite(wu_cfgbuf, n, name, v, wu_outbuf, sizeof wu_outbuf);
    int ok = 0;
    if (o >= 0) {
        FILE *f = fopen(CFG ".tmp", "w");
        if (f) {
            ok = fwrite(wu_outbuf, 1, (size_t)o, f) == (size_t)o;
            ok = !fclose(f) && ok;
            ok = ok && !rename(CFG ".tmp", CFG);
            if (!ok) unlink(CFG ".tmp");
        }
    }
    if (ok) g_on[gi] = v;
    pthread_mutex_unlock(&g_cfg_mu);
    if (!ok) { lg("webui: settings.txt NOT written (%s)", name); wu_json(c, 500, "{\"ok\":false,\"error\":\"write failed\"}"); return; }
    lg("webui: %s=%d (%s)", name, v, live ? "live" : "applies at the next game start");
    wu_json(c, 200, live ? "{\"ok\":true,\"live\":true}" : "{\"ok\":true,\"live\":false}");
}

/* ---- file the game has no row for (edited inside the Offline Store notice card of the web page): store.txt (Offline
   Store notice text, followed live by store_tick), so it may be written while the game runs. Same temp file + rename as settings.txt. */
#define WU_STORE_FILE DIR_ "/store.txt"
static char wu_filebuf[4096];
static size_t wu_file_load(const char *path) {
    size_t n = 0; FILE *f = fopen(path, "r");
    if (f) { n = fread(wu_filebuf, 1, sizeof wu_filebuf - 1, f); fclose(f); }
    wu_filebuf[n] = 0;
    return n;
}
static int wu_file_put(const char *path, const char *d, size_t n) {
    char tmp[128]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    int ok = fwrite(d, 1, n, f) == n;
    ok = !fclose(f) && ok;
    ok = ok && !rename(tmp, path);
    if (!ok) unlink(tmp);
    return ok ? 0 : -1;
}
static void wu_get_files(int c) {
    pthread_mutex_lock(&g_cfg_mu);
    size_t n = wu_file_load(WU_STORE_FILE), o = 0;
    char *t = wu_filebuf;
    if (n >= 3 && (unsigned char)t[0] == 0xEF && (unsigned char)t[1] == 0xBB && (unsigned char)t[2] == 0xBF) t += 3;
    o = (size_t)snprintf(wu_outbuf, sizeof wu_outbuf, "{\"store_lines\":%d,\"store_line\":%d,\"store\":\"",
                         WU_ST_LINES, WU_ST_LINE);
    for (char *r = t; *r; r++) if (*r == '\r') *r = ' ';
    wu_json_str(wu_outbuf, sizeof wu_outbuf, &o, t);
    wu_put(wu_outbuf, sizeof wu_outbuf, &o, "\"}");
    pthread_mutex_unlock(&g_cfg_mu);
    wu_reply(c, 200, "application/json", NULL, wu_outbuf, o);
}
static void wu_post_files(int c, const struct wu_req *r) {
    static char text[WU_ST_LINES * (WU_ST_LINE + 1) + 8];
    int k = wu_parse_files(r->body, r->blen, text, sizeof text), ok = 0;
    if (k == -2) { wu_json(c, 400, "{\"ok\":false,\"error\":\"store text: at most 8 lines of 120 bytes\"}"); return; }
    if (k < 0) { wu_json(c, 400, "{\"ok\":false,\"error\":\"bad body\"}"); return; }
    pthread_mutex_lock(&g_cfg_mu);
    {
        size_t n = strlen(text);
        if (n < sizeof text - 1) text[n++] = '\n';
        ok = !wu_file_put(WU_STORE_FILE, text, n);
        lg("webui: store.txt (%zu bytes) %s", n, ok ? "written" : "NOT written");
    }
    pthread_mutex_unlock(&g_cfg_mu);
    if (!ok) { wu_json(c, 500, "{\"ok\":false,\"error\":\"write failed\"}"); return; }
    wu_json(c, 200, "{\"ok\":true}");
}

static void wu_handle(int c) {
    static char buf[WEBUI_REQ_MAX + 1];
    size_t n = 0; struct wu_req r; int st = 1;
    while (n < WEBUI_REQ_MAX) {
        ssize_t got = recv(c, buf + n, WEBUI_REQ_MAX - n, 0);
        if (got <= 0) break;
        n += (size_t)got;
        if ((st = wu_parse(buf, n, &r)) != 1) break;
    }
    if (st == 1 && n >= WEBUI_REQ_MAX) st = -1;
    if (st == 1) return;                                   /* timeout / closed early */
    if (st < 0) { wu_json(c, n >= WEBUI_REQ_MAX ? 413 : 400, "{\"ok\":false}"); return; }
    if (!wu_same_origin(&r)) { wu_json(c, 403, "{\"ok\":false,\"error\":\"cross-origin\"}"); return; }
    int get = !strcmp(r.method, "GET"), post = !strcmp(r.method, "POST");
    if (get && !strcmp(r.path, "/")) {
#if defined(WEBUI_HTML_GZ) && WEBUI_HTML_GZ
        wu_reply(c, 200, "text/html; charset=utf-8", "Content-Encoding: gzip\r\n", WEBUI_HTML, WEBUI_HTML_LEN);
#else
        wu_reply(c, 200, "text/html; charset=utf-8", NULL, WEBUI_HTML, WEBUI_HTML_LEN);
#endif
    } else if (get && !strcmp(r.path, "/api/settings")) wu_get_settings(c);
    else if (post && !strcmp(r.path, "/api/settings")) wu_post_settings(c, &r);
    else if (get && !strcmp(r.path, "/api/files")) wu_get_files(c);
    else if (post && !strcmp(r.path, "/api/files")) wu_post_files(c, &r);
    else if (get && !strcmp(r.path, "/api/status")) {
        char j[256];
        if (!wu_ip[0]) wu_find_ip();
        int l = wu_status_json(j, sizeof j, VERSION, wu_game_running(), wu_shortcut_installed(), wu_ip, WEBUI_PORT);
        if (l < 0) wu_json(c, 500, "{\"ok\":false}"); else wu_reply(c, 200, "application/json", NULL, j, (size_t)l);
    } else if (get && !strcmp(r.path, "/api/shortcut")) {
        wu_json(c, 200, wu_shortcut_installed() ? "{\"installed\":true}" : "{\"installed\":false}");
    } else if (post && !strcmp(r.path, "/api/shortcut")) {
        int act = wu_parse_action(r.body, r.blen); char err[96] = "", j[192];
        if (act < 0) { wu_json(c, 400, "{\"ok\":false,\"error\":\"bad body\"}"); return; }
        if (wu_sc_is_busy()) { wu_json(c, 409, "{\"ok\":false,\"error\":\"the shortcut is being installed, try again later\"}"); return; }
        wu_sc_busy = (long)time(NULL);
        int rc = act == 1 ? wu_shortcut_install(err, sizeof err) : wu_shortcut_remove(err, sizeof err);
        wu_sc_busy = 0;
        if (rc) lg("webui: shortcut %s failed: %s", act == 1 ? "install" : "remove", err);
        else notify("home screen shortcut %s", act == 1 ? "installed" : "removed");
        snprintf(j, sizeof j, "{\"ok\":%s,\"error\":\"%s\"}", rc ? "false" : "true", err);
        wu_json(c, rc ? 500 : 200, j);
    } else if (post && !strcmp(r.path, "/api/launch")) {
        char err[96] = "", j[192];
        int rc = wu_launch_game(err, sizeof err);
        if (rc == 1) { wu_json(c, 409, "{\"ok\":false,\"error\":\"game_running\"}"); return; }
        snprintf(j, sizeof j, "{\"ok\":%s,\"error\":\"%s\"}", rc ? "false" : "true", err);
        wu_json(c, rc ? 500 : 200, j);
    } else wu_json(c, 404, "{\"ok\":false}");
}

/* -1 with errno and *step = the call that failed */
static int wu_listen(const char **step) {
    int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    *step = "socket";
    if (s < 0) return -1;
    if (setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one)) lg("webui: SO_REUSEADDR errno %d (ignored)", errno);
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(WEBUI_PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
    *step = "bind";
    if (bind(s, (struct sockaddr *)&a, sizeof a)) { int e = errno; close(s); errno = e; return -1; }
    *step = "listen";
    if (listen(s, 8)) { int e = errno; close(s); errno = e; return -1; }
    return s;
}

/* ---- Payload Manager uninstall -> remove the home screen shortcut.
   Payload Manager has no uninstall hook: deleting a payload only removes its slot folder
   /data/pldmgr/payloads/<slot>/<file>.elf (ps5-payload-manager src/slot.c slot_delete_unlocked) and its autoload
   line; the running payload is not stopped or told. So the payload watches for it: when a Leonida ELF was in Payload
   Manager's storage at start and none is there any more on 3 checks in a row (30 s, so a slot replaced by an update
   is not taken for a delete), the shortcut is uninstalled and shortcut.state says "uninstalled" (installed again
   automatically when the payload is installed and started again). Started another way (no ELF in the storage at
   start), nothing is watched. */
#define WU_PM_DIR "/data/pldmgr/payloads"
static int wu_ncase(const char *a, const char *b, size_t n) {   /* no strncasecmp import */
    for (size_t i = 0; i < n; i++) if (!a[i] || wu_lc((unsigned char)a[i]) != wu_lc((unsigned char)b[i])) return 0;
    return 1;
}
static int wu_name_is_ours(const char *n) {        /* "leonida" in the name (any case), ending in .elf */
    size_t l = strlen(n);
    if (l < 4 || !wu_ncase(n + l - 4, ".elf", 4)) return 0;
    for (size_t i = 0; i + 7 <= l; i++) if (wu_ncase(n + i, "leonida", 7)) return 1;
    return 0;
}
static int wu_pm_has_us(void) {                    /* 1 = found, 0 = not found, -1 = no Payload Manager storage */
    DIR *d = opendir(WU_PM_DIR);
    if (!d) return -1;
    int found = 0; char path[512];
    for (struct dirent *e; !found && (e = readdir(d));) {
        if (e->d_name[0] == '.') continue;
        if (wu_name_is_ours(e->d_name)) { found = 1; break; }   /* old flat layout */
        snprintf(path, sizeof path, WU_PM_DIR "/%s", e->d_name);
        DIR *s = opendir(path);
        if (!s) continue;
        for (struct dirent *f; (f = readdir(s));) if (wu_name_is_ours(f->d_name)) { found = 1; break; }
        closedir(s);
    }
    closedir(d);
    return found;
}
static int wu_pm_state = -2;   /* -2 not checked yet, 0 not watched, 1 watching, 2 done */
static int wu_pm_miss;
static void wu_pm_watch(void) {
    int h = wu_pm_has_us();
    if (wu_pm_state == -2) {
        wu_pm_state = h == 1;
        lg("webui: Payload Manager watch: %s", h == 1 ? "Leonida ELF found in " WU_PM_DIR ", watching for an uninstall"
                                              : "no Leonida ELF in Payload Manager storage, not watching");
        return;
    }
    if (wu_pm_state != 1) return;
    if (h != 0) { if (wu_pm_miss) lg("webui: Payload Manager watch: ELF back (update?)"); wu_pm_miss = 0; return; }
    lg("webui: Payload Manager watch: Leonida ELF not in storage (%d/3)", ++wu_pm_miss);
    if (wu_pm_miss < 3) return;
    wu_pm_state = 2;
    char st[96]; wu_sc_state_read(st, sizeof st);
    struct stat sb;
    if (stat(WU_TILE_SYS "/param.json", &sb) && strcmp(st, "ok")) { lg("webui: Payload Manager watch: uninstalled, no shortcut to remove"); return; }
    if (wu_sc_is_busy()) { lg("webui: Payload Manager watch: shortcut busy, not removed"); return; }
    wu_sc_busy = (long)time(NULL);
    char err[96] = "";
    lg("webui: Payload Manager watch: payload uninstalled, removing the home screen shortcut ...");
    int rc = wu_shortcut_remove(err, sizeof err);
    wu_sc_busy = 0;
    wu_sc_state("%s", "uninstalled");
    lg("webui: Payload Manager watch: shortcut remove -> %s %s", rc ? "failed:" : "ok", err);
    notify(rc ? "Leonida Enhanced Edition uninstalled: shortcut NOT removed (%s)" : "Leonida Enhanced Edition uninstalled: home screen shortcut removed%s", err);
}

static void *wu_thread(void *arg) {
    (void)arg;
    syscall(SYS_thr_set_name, -1, "leonida-webui");
    lg("webui: thread running");
    int s = -1, fails = 0, told = 0, first = 1;
    for (;;) {
        if (s < 0) {
            const char *step = "";
            if ((s = wu_listen(&step)) < 0) {              /* port busy (old copy closing): retry */
                int e = errno; fails++;
                if (fails <= 10 || fails % 60 == 0) lg("webui: %s on port %d failed (errno %d), try %d", step, WEBUI_PORT, e, fails);
                if (fails == 5 && !told) { told = 1; notify("web settings NOT available: %s port %d failed (errno %d). Still trying.", step, WEBUI_PORT, e); }
                sleep(fails < 10 ? 1 : 5);
                continue;
            }
            wu_find_ip();
            lg("webui: listening on %s:%d (after %d failed tries)", wu_ip[0] ? wu_ip : "0.0.0.0", WEBUI_PORT, fails);
            if (!told || fails) {
                if (wu_ip[0]) notify("Web settings: http://%s:%d", wu_ip, WEBUI_PORT);
                else notify("Web settings on port %d (no network address yet)", WEBUI_PORT);
            }
            told = 1; fails = 0;
        }
        static long pm_next;
        if ((long)time(NULL) >= pm_next) { pm_next = (long)time(NULL) + 10; wu_pm_watch(); }
        struct pollfd p = { s, POLLIN, 0 };
        int pr = poll(&p, 1, 500);
        if (pr < 0 && errno != EINTR) { lg("webui: poll errno %d, reopening", errno); close(s); s = -1; continue; }
        if (pr <= 0) continue;
        if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) { lg("webui: listener died, reopening"); close(s); s = -1; continue; }
        int c = accept(s, NULL, NULL);
        if (c < 0) {
            if (errno != EINTR && errno != EAGAIN && errno != ECONNABORTED) { lg("webui: accept errno %d, reopening", errno); close(s); s = -1; }
            continue;
        }
        if (first) { first = 0; lg("webui: first connection"); }
        int fl = fcntl(c, F_GETFL, 0);                     /* BSD: accepted sockets inherit O_NONBLOCK */
        if (fl >= 0 && (fl & O_NONBLOCK)) fcntl(c, F_SETFL, fl & ~O_NONBLOCK);
        struct timeval tv = { 2, 0 };
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#ifdef SO_NOSIGPIPE
        int one = 1; setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
        wu_handle(c);
        close(c);
    }
    return NULL;
}

/* main(): after load_config, before anything that can block. Failure is logged and shown. */
static void webui_start(void) {
    lg("webui: starting");
    signal(SIGPIPE, SIG_IGN);
    pthread_t t; pthread_attr_t at;
    int rc = pthread_attr_init(&at);
    if (!rc) {
        if (pthread_attr_setstacksize(&at, 512 * 1024)) lg("webui: stack size not set (default used)");
        rc = pthread_create(&t, &at, wu_thread, NULL);
        pthread_attr_destroy(&at);
        if (!rc) pthread_detach(t);   /* not pthread_attr_setdetachstate: no working payload imports it */
        if (rc) lg("webui: pthread_create with attributes failed (%d), trying the defaults", rc);
    }
    if (rc && !(rc = pthread_create(&t, NULL, wu_thread, NULL))) pthread_detach(t);
    if (rc) { lg("webui: thread not started (%d)", rc); notify("web settings NOT available: thread not started (%d)", rc); }
    else lg("webui: thread created");
    wu_shortcut_auto();
}
#endif
