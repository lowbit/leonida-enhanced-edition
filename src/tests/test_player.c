/* player.c against a stand-in for the console: no process is ever started between a launch of GTA VI and its end, never while
   another game runs, never a second one; none runs with Custom radio off; and it comes back when it has ended. Named cases,
   then random days with starts, closes, crashes, a console that sleeps, other games, settings, Leonida loaded again and older players. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>

/* ---- the console */
/* ki_comm holds the name a payload gives itself (offset 447 in the SDK, where elfldr and ftpsrv read it), ki_tdname nothing we know */
struct kinfo_proc { int ki_pid; char ki_comm[20], ki_tdname[17]; struct timeval ki_start; };
#define LEONIDA_PROC_LIST_H
#define PLAYER_ID "abc"
enum kind { NOBODY, OURS, OTHER_BUILD, OLD, FOREIGN };       /* OLD: 2.1.1, knows "stop" only; FOREIGN: does not stop */
static int64_t T;                                            /* ms */
static struct { int64_t from, to; } gta, other, misc, host;  /* processes: alive when from <= T < to. host: YouTube, misc: a payload */
static char titles[10][10];
static struct { enum kind kind; int64_t from; int game, attach_n; int64_t deaf_to; } pl;
static int stubborn, loader_up, loader_eats, loader_slow, connects, loads, stops, setting, verbose;
static char last_note[512];
static int alive(int64_t from, int64_t to) { return from <= T && T < to; }
static int proc_each(int (*each)(const struct kinfo_proc *, void *), void *arg) {
    struct kinfo_proc k[8]; int n = 0; memset(k, 0, sizeof k);
#define P(comm, title, at) (k[n].ki_pid = n + 1, strcpy(k[n].ki_comm, comm), strcpy(k[n].ki_tdname, "thread"), strcpy(titles[n + 1], title), \
                           k[n].ki_start.tv_sec = 1000000 + (at) / 1000, k[n].ki_start.tv_usec = (at) % 1000 * 1000, n++)
    P("SceShellUI", "", -1000000); P("eboot.bin", "NPXS40112", -900000); P("eboot.bin", "", -900000);   /* the console's own: always there */
    if (alive(gta.from, gta.to)) P("eboot.bin", "PPSA38500", gta.from);
    if (alive(other.from, other.to)) P("eboot.bin", other.from & 1 ? "CUSA07671" : "PPSA01317", other.from);
    if (alive(host.from, host.to)) P("eboot.bin", "PPSA01650", host.from);
    if (alive(misc.from, misc.to)) P("payload.elf", "", misc.from);
    if (pl.kind && pl.from <= T) P(pl.kind <= OTHER_BUILD ? "leonida-radio" : "payload.elf", "", pl.from);
    for (int i = 0; i < n; i++) { int r = each(&k[i], arg); if (r) return r; }
    return 0;
}
static int title_of(pid_t pid, char out[16]) { if (!titles[pid][0]) return -1; strcpy(out, titles[pid]); return 0; }
static struct { int used, stream; char in[4][128]; int nin; } fds[64];
static int f_socket(int d, int type, int p) {
    (void)d; (void)p;
    for (int i = 3; i < 64; i++) if (!fds[i].used) { memset(&fds[i], 0, sizeof fds[i]); fds[i].used = 1; fds[i].stream = type == SOCK_STREAM; return i; }
    assert(!"sockets leak"); return -1;
}
static int f_close(int s) { assert(s >= 3 && fds[s].used); fds[s].used = 0; return 0; }
static int f_setsockopt(int s, int l, int o, const void *v, socklen_t n) { (void)s; (void)l; (void)o; (void)v; (void)n; return 0; }
static int hears(void) { return pl.kind && pl.from <= T && T >= pl.deaf_to; }
static int f_bind(int s, const struct sockaddr *a, socklen_t n) {
    (void)s; (void)n; assert(ntohs(((const struct sockaddr_in *)a)->sin_port) == 9118);
    return hears() ? -1 : 0;
}
static int f_connect(int s, const struct sockaddr *a, socklen_t n) {
    (void)n; assert(fds[s].stream && ntohs(((const struct sockaddr_in *)a)->sin_port) == 9021);
    connects++;
    if (loader_slow) { errno = EINPROGRESS; return -1; }
    if (!loader_up) { errno = ECONNREFUSED; return -1; }
    /* the rule */
    assert(!alive(gta.from, gta.to));
    assert(!alive(other.from, other.to) && !(alive(host.from, host.to) && T - host.from < 30000) && !(alive(misc.from, misc.to) && T - misc.from < 5000));
    assert(!pl.kind); assert(setting);
    loads++;
    return 0;
}
static int f_poll(struct pollfd *p, nfds_t n, int ms) { (void)p; (void)n; T += ms; return 0; }   /* a loader that hangs */
static int f_fcntl(int s, int c, int v) { assert(fds[s].stream && (c == F_SETFL || !v)); return 0; }
static ssize_t f_send(int s, const void *b, size_t n, int fl) {
    (void)b; (void)fl; assert(fds[s].stream);
    if (!loader_eats) { pl.kind = OURS; pl.from = T + 300; pl.game = pl.attach_n = 0; pl.deaf_to = 0; }
    return (ssize_t)n;
}
static void reply(int s, const char *t) { if (fds[s].nin < 4) snprintf(fds[s].in[fds[s].nin++], 128, "%s", t); }
static ssize_t f_sendto(int s, const void *b, size_t n, int fl, const struct sockaddr *a, socklen_t al) {
    (void)fl; (void)al; char c[128], r[128]; assert(ntohs(((const struct sockaddr_in *)a)->sin_port) == 9112 && n < sizeof c);
    memcpy(c, b, n); c[n] = 0;
    if (!hears()) return (ssize_t)n;
    int k; if (!strcmp(c, "stop")) { stops++; if (pl.kind != FOREIGN && !stubborn) pl.kind = NOBODY; return (ssize_t)n; }
    if (pl.kind > OTHER_BUILD) return (ssize_t)n;
    if (!strcmp(c, "hello")) { snprintf(r, sizeof r, "leonida-player 1 %s %s", pl.kind == OURS ? "abc" : "def", pl.game ? "game" : "idle"); reply(s, r); }
    else if (sscanf(c, "attach %d", &k) == 1) { pl.game = 1; pl.attach_n = k; snprintf(r, sizeof r, "attached %d", k); reply(s, r); }
    else if (!strcmp(c, "detach")) pl.game = 0;
    return (ssize_t)n;
}
static ssize_t f_recv(int s, void *b, size_t n, int fl) {
    assert(fl == MSG_DONTWAIT);
    if (!fds[s].nin) { errno = EAGAIN; return -1; }
    size_t k = strlen(fds[s].in[0]); assert(k < n); memcpy(b, fds[s].in[0], k);
    memmove(fds[s].in[0], fds[s].in[1], sizeof fds[s].in - 128); fds[s].nin--;
    return (ssize_t)k;
}
static int f_usleep(unsigned us) { T += us / 1000; return 0; }
static int f_clock(int c, struct timespec *t) { (void)c; t->tv_sec = T / 1000; t->tv_nsec = T % 1000 * 1000000; return 0; }
static int f_tod(struct timeval *t, void *z) { (void)z; t->tv_sec = 1000000 + T / 1000; t->tv_usec = T % 1000 * 1000; return 0; }
static char g_cfg_path[64];
static int f_stat(const char *p, struct stat *st) {
    memset(st, 0, sizeof *st);
    if (strcmp(p, "/data/leonida-ee/settings.txt")) return -1;
    st->st_mtime = 5 + setting; st->st_size = 9; return 0;
}
static size_t f_fread(void *b, size_t s, size_t n, FILE *f) { memset(b, '"', s * n); return fread(b, s, n, f); }   /* what lay in the buffer before */
static const char *param_json;                               /* of any title, NULL = not there */
static FILE *f_fopen(const char *p, const char *m) {
    (void)m; if (strstr(p, "param.json")) return param_json ? fmemopen((void *)(uintptr_t)param_json, strlen(param_json), "r") : NULL;
    FILE *f = fopen(g_cfg_path, "w+"); assert(f);
    fprintf(f, "# Custom radio=%d\nGore=1\n custom Radio \t= %d\nCustom radio volume=%d\n", !setting, setting, !setting); rewind(f); return f;
}
#define socket f_socket
#define close f_close
#define setsockopt f_setsockopt
#define bind f_bind
#define connect f_connect
#define send f_send
#define poll f_poll
#define fcntl f_fcntl
#define sendto f_sendto
#define recv f_recv
#define usleep f_usleep
#define clock_gettime f_clock
#define gettimeofday f_tod
#define stat(p, s) f_stat(p, s)
#define fopen f_fopen
#define fread f_fread
#include "quiet.c"
#include "player.c"
#undef stat
#undef fopen
#undef fread
void lg(const char *f, ...) { va_list a; if (!verbose) return; va_start(a, f); printf("%9.2f ", T / 1000.0); vprintf(f, a); puts(""); va_end(a); }
void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); lg("NOTE %s", last_note); }

/* ---- main.c and the core, as far as they use player.c. test_home.c puts the update check into the same loop */
#ifndef HOME_STEP
#define HOME_STEP()     player_home(0)
#define GAME_STARTS()
#define LEONIDA_LOADED()
#endif
static int told, with, attached_this, after_game;
static void leonida_starts(void) {
    memset(&g_home, 0, sizeof g_home); if (g_talk.s >= 0) f_close(g_talk.s);
    memset(&g_talk, 0, sizeof g_talk); g_talk.s = -1; g_with = 0;
    told = alive(gta.from, gta.to); with = after_game = 0; last_note[0] = 0;
    LEONIDA_LOADED();
}
static void home(int64_t ms) {                               /* the game does not run: ms of waiting, or until it starts */
    player_home_begin(!told, after_game);
    for (int64_t end = T + ms; T < end && !alive(gta.from, gta.to); T += 20) {
        int r = HOME_STEP();
        if (r == 1 && !told) assert(!strstr(last_note, "waits"));   /* never "wait" and "ready" together */
        if (r) told = 1;
    }
}
static void game(int64_t ms, int on) {                       /* GTA VI starts now and runs so long */
    int l = loads; after_game = 1; GAME_STARTS(); gta.from = T; gta.to = T + ms; with = 0; attached_this = 0;
    for (int s = 0; T < gta.to; s++) {
        if (s == 15 && on) { with = player_attach(7, 1, 2, 3); attached_this = with; }
        if (with == PLAYER_OURS && player_gone()) with = 0;
        T += 1000;
    }
    if (with) player_cmd(with == PLAYER_OURS ? "detach" : "pause");
    assert(loads == l);
}
static void fresh(void) {
    memset(&pl, 0, sizeof pl); gta.from = gta.to = other.from = other.to = misc.from = misc.to = host.from = host.to = 0;
    loader_up = setting = 1; stubborn = loader_eats = loader_slow = connects = loads = stops = 0; last_note[0] = 0; T += 1000000; leonida_starts();
}
#define SAY(x) do { if (verbose) puts("-- " x); } while (0)

static void names(void) {
    static const struct { const char *json, *name; } N[] = { { NULL, "PPSA01317" }, { "", "PPSA01317" }, { "{\"titleName\"", "PPSA01317" },
        { "{\"localizedParameters\": {\"defaultLanguage\": \"en-US\", \"de-DE\": {\"titleName\": \"Spiel\"}, \"en-US\": {\n \"titleName\": \"Gran Turismo\u2122 7\"}}}", "Gran Turismo\u2122 7" }, { "{\"defaultLanguage\":\"en-US\",\"el-GR\":{\"titleName\":\"G\"}}", "G" },
        { "{\"de-DE\": {\"titleName\":\"Spiel\"}, \"en-US\": {\n \"titleName\" : \"Gran Turismo\u2122 7\"}}", "Gran Turismo\u2122 7" },
        { "{\"ja-JP\": {\"titleName\":\"Only this\"}}", "Only this" }, { "{\"titleName\":\"a \\\"b\\\"\"}", "PPSA01317" }, { "{\"titleName\":\"\"}", "PPSA01317" },
        { "{\"titleName\":\"no end", "PPSA01317" }, { "{\"titleName\":\"0123456789012345678901234567890123456789012345678901234567890123456789012345678901234567890\"}", "PPSA01317" } };
    for (size_t i = 0; i < sizeof N / sizeof *N; i++) { char b[80]; param_json = N[i].json; name_of("PPSA01317", b, sizeof b); assert(!strcmp(b, N[i].name)); }
    param_json = NULL;
}
static void named_cases(void) {
    fresh(); SAY("three games, one load");
    home(20000); assert(loads == 1 && pl.kind == OURS && told && !last_note[0]);   /* main.c says it */
    for (int i = 0; i < 3; i++) { game(60000, 1); assert(attached_this == PLAYER_OURS && with == PLAYER_OURS); home(20000); assert(!pl.game); }
    assert(loads == 1 && stops == 0);
    SAY("Leonida loaded again: the same player is kept"); leonida_starts(); home(5000); assert(loads == 1 && told && !stops);
    SAY("another build's player is replaced on the home screen"); pl.kind = OTHER_BUILD; home(40000); assert(loads == 2 && stops == 1 && pl.kind == OURS);
    SAY("in a game it is used"); pl.kind = OTHER_BUILD; leonida_starts(); game(60000, 1); assert(attached_this == PLAYER_OURS && loads == 2);
    SAY("switched off: it ends"); setting = 0; home(20000); assert(!pl.kind && loads == 2);
    SAY("off: nothing is started"); game(60000, 0); home(200000); assert(loads == 2);
    SAY("on, off and on again on the home screen"); player_home_begin(0, 0);
    for (int i = 0; i < 3; i++) { setting = i != 1; for (int k = 0; k < 1500; k++) { player_home(0); T += 20; } assert(pl.kind == (i == 1 ? NOBODY : OURS)); }
    assert(loads == 4); setting = 0; home(20000); loads = 2; last_note[0] = 0;
    SAY("switched on in the game: ready after it, and said"); last_note[0] = 0; gta.from = T; gta.to = T + 30000; setting = 1; game(30000, 0);
    home(19000); assert(loads == 2); home(40000); assert(loads == 3 && strstr(last_note, "ready"));

    fresh(); SAY("no quiet: a new process every second: waits, says so once, goes on when it is over");
    player_home_begin(1, 0); int64_t t0 = T; int ready = 0;
    while (T < t0 + 100000) { misc.from = T / 1000 * 1000; misc.to = T + 100000; ready |= player_home(0); T += 20; assert(ready == (T - t0 > 61000) || T - t0 > 60000); }
    assert(!loads && ready && strstr(last_note, "waits for a quiet moment")); last_note[0] = 0;
    while (!last_note[0]) { player_home(0); T += 20; } assert(loads == 1 && strstr(last_note, "is ready"));
    fresh(); SAY("switched on after ten minutes at home, another payload just started"); setting = 0; player_home_begin(1, 0);
    for (int64_t e = T + 600000; T < e; T += 20) player_home(0);
    setting = 1; misc.from = T - 200; misc.to = T + 100000; while (!loads) { player_home(0); T += 20; } assert(T - misc.from < 7000);   /* 5 s: f_connect */
    fresh(); SAY("payloads of the autoload behind Leonida: 5 s after the last one"); misc.from = T + 3000; misc.to = T + 999999; t0 = T;
    player_home_begin(1, 0); while (!loads) { player_home(0); T += 20; } assert(T - t0 >= 8000 && T - t0 < 10000);
    for (int64_t odd = 0; odd < 2; odd++) {
        fresh(); SAY("another game has been running: not before 20 s after its end"); other.from = T - 3600000 + odd; other.to = T + 90000; player_home_begin(1, 0); t0 = T;
        for (ready = 0; !loads; T += 20) { ready |= player_home(0); if (T == t0 + 80000) assert(ready && strstr(last_note, "Close it")); } assert(T - other.to >= 18900 && T - other.to < 23000);
        told = 1; home(10000); assert(pl.kind == OURS && strstr(last_note, "is ready"));
    }
    fresh(); SAY("the message names the app, and main.c does not say ready with it"); other.from = T - 9000; other.to = T + 90000;
    param_json = "{\"titleName\": \"Some Game\"}"; home(70000); param_json = NULL;
    assert(told && !loads && !strcmp(last_note, "Custom radio waits until Some Game is closed. Close it and wait for the message that Custom radio is ready."));
    home(60000); assert(loads == 1 && strstr(last_note, "is ready"));
    fresh(); SAY("off and on again: the wait is counted anew"); other.from = T - 9000; other.to = INT64_MAX; player_home_begin(1, 0); t0 = T;
    while (T < t0 + 200000) { setting = T < t0 + 40000 || T > t0 + 150000; player_home(0); T += 20; } assert(!loads && !last_note[0]);
    while (T < t0 + 215000) { player_home(0); T += 20; } assert(!loads && strstr(last_note, "Close it"));
    fresh(); SAY("a kept player ends at home: one new one, and said"); home(20000); leonida_starts(); player_home_begin(0, 0); last_note[0] = 0;
    for (int i = 0; i < 3; i++) { for (int k = 0; k < 2000; k++) { player_home(0); T += 20; } assert(loads == (i ? 2 : 1) && (i != 1 || strstr(last_note, "is ready"))); pl.kind = NOBODY; }
    fresh(); SAY("YouTube, from which the jailbreak started, stays open: 30 s"); host.from = T - 12000; host.to = INT64_MAX; home(17000); assert(!loads); home(20000); assert(loads == 1 && pl.kind == OURS && told);
    fresh(); SAY("a loader that hangs: half a second"); loader_slow = 1; player_home_begin(1, 0); int64_t longest = 0;
    for (int64_t e = T + 30000, was; T < e; T += 20) { was = T; player_home(0); if (T - was > longest) longest = T - was; } assert(connects == 1 && longest == 500 && strstr(last_note, "did not start"));

    fresh(); SAY("GTA VI before the player is ready: none in this game, then it is"); home(3000); assert(!loads && !told);
    game(60000, 1); assert(!attached_this && !loads); home(30000); assert(loads == 1 && told); game(60000, 1); assert(attached_this == PLAYER_OURS);
    fresh(); SAY("Leonida loaded in a running game"); gta.from = T - 60000; gta.to = T + 100000; leonida_starts(); game(60000, 1);
    assert(!attached_this && !loads && told); home(30000); assert(loads == 1 && strstr(last_note, "ready"));

    fresh(); SAY("the player ends in the game: noticed, not started there, once at home"); home(20000); gta.from = T; gta.to = T + 90000;
    for (int s = 0; s < 90; s++) { if (s == 15) assert(player_attach(7, 1, 2, 3) == PLAYER_OURS); if (s == 30) pl.kind = NOBODY; if (s >= 15 && player_gone()) with = -1; T += 1000; }
    assert(with == -1 && loads == 1); after_game = 1; home(30000); assert(loads == 2 && pl.kind == OURS);
    SAY("it ends at home, again and again: one load a stay"); pl.kind = NOBODY; home(100000); assert(loads == 3); pl.kind = NOBODY;
    for (int64_t e = T + 100000; T < e; T += 20) { player_home(0); pl.kind = NOBODY; } assert(loads == 3 && strstr(last_note, "has ended"));

    fresh(); SAY("the loader takes it and nothing runs"); loader_eats = 1; home(100000); assert(loads == 1 && told && strstr(last_note, "did not start"));
    fresh(); SAY("no loader"); loader_up = 0; home(100000); assert(!loads && told && strstr(last_note, "did not start"));

    fresh(); SAY("a player of 2.1.1 at home: told to end, then ours"); pl.kind = OLD; home(40000); assert(stops == 1 && loads == 1 && pl.kind == OURS);
    fresh(); SAY("a player of 2.1.1 in a game: used, replaced after it"); pl.kind = OLD; gta.from = T - 9; gta.to = T + 9; leonida_starts(); game(60000, 1);
    assert(attached_this == PLAYER_OTHER && !stops); home(60000); assert(loads == 1 && pl.kind == OURS);
    fresh(); SAY("one of another build that answers and does not end: told once, then left to play, and the game is not held up"); pl.kind = OTHER_BUILD; stubborn = 1; int64_t was = T;
    player_home_begin(1, 0); while (!player_home(0)) T += 20; assert(T - was < 20000 && stops == 1 && !last_note[0]);
    for (int64_t e = T + 3600000; T < e; T += 20) assert(player_home(0) == 1);
    assert(stops == 1 && !loads && !last_note[0]); game(60000, 1); assert(attached_this == PLAYER_OURS); stubborn = 0;
    home(40000); assert(stops == 2 && loads == 1 && pl.kind == OURS);
    SAY("another one of them after a load in the same stay is told anew"); player_home_begin(1, 0);
    for (int i = 0; i < 2; i++) { pl.kind = OTHER_BUILD; for (int64_t e = T + 40000; T < e; T += 20) player_home(0); }
    assert(stops == 4 && loads == 3 && pl.kind == OURS);
    fresh(); SAY("another mod's player that stays"); pl.kind = FOREIGN; home(60000); assert(!loads && stops == 1 && told); game(60000, 1); assert(attached_this == PLAYER_OTHER);
    SAY("with the radio off it is not touched"); setting = 0; stops = 0; home(60000); assert(!stops);

    fresh(); SAY("the console slept: deaf for a while, no second one, no message"); home(20000); last_note[0] = 0; pl.deaf_to = T + 12000; home(60000);
    assert(loads == 1 && !stops && !last_note[0]);
    SAY("the same in the stay it was loaded in"); fresh(); player_home_begin(1, 0);
    for (int64_t e = T + 20000; T < e; T += 20) player_home(0);
    T += 3600000; pl.deaf_to = T + 12000; last_note[0] = 0; for (int64_t e = T + 60000; T < e; T += 20) player_home(0);
    assert(loads == 1 && !stops && !last_note[0]);
    SAY("deaf when a game wants it: no Custom, and said at home that it is back"); gta.from = T; gta.to = T + 20000; T += 15000; pl.deaf_to = T + 6000;
    assert(player_attach(7, 1, 2, 3) == PLAYER_NONE); T += 5000; after_game = 1; told = 1; home(10000); assert(loads == 1 && strstr(last_note, "is ready"));
    SAY("deaf in a game"); gta.from = T; gta.to = T + 90000; assert(player_attach(7, 1, 2, 3)); pl.deaf_to = T + 40000;
    for (int s = 0; s < 80; s++) { assert(!player_gone()); T += 1000; }
    SAY("hangs for good"); gta.to = T; last_note[0] = 0; pl.deaf_to = INT64_MAX; home(60000); assert(loads == 1 && strstr(last_note, "does not answer"));
    SAY("it answers after all: said too"); pl.deaf_to = 0; player_home_begin(0, 1); pl.deaf_to = T + 45000; for (int64_t e = T + 60000; T < e; T += 20) player_home(0);
    assert(loads == 1 && strstr(last_note, "is ready"));
    SAY("Leonida was gone when the game closed"); fresh(); home(20000); pl.game = 1; leonida_starts(); home(5000); assert(!pl.game && loads == 1);
}

static int rnd(int n) { return rand() % n; }
static int day;
static void which(int s) { (void)s; printf("day %d at %lld ms: player %d from %lld deaf %lld\n", day, (long long)T, pl.kind, (long long)pl.from, (long long)pl.deaf_to); fflush(stdout); _exit(3); }
static void random_days(int days) {
    signal(SIGABRT, which);
    int games = 0, with_radio = 0;
    for (day = 0; day < days; day++) {
        srand((unsigned)day); fresh();
        if (!rnd(6)) pl.kind = OTHER_BUILD + rnd(3);
        setting = rnd(4) != 0;
        for (int step = 0; step < 25; step++) {
            int l = loads, s0 = stops, was = setting;
            loader_up = rnd(12) != 0; loader_eats = !rnd(20);
            if (!rnd(5)) { other.from = T + rnd(20000) - rnd(2) * 100000; other.to = other.from + rnd(200000); }
            if (!rnd(9)) { host.from = T; host.to = T + rnd(400000); }
            if (!rnd(3)) { misc.from = T + rnd(8000); misc.to = misc.from + rnd(9000); }
            if (!rnd(12) && pl.kind <= OTHER_BUILD) pl.deaf_to = T + rnd(15000);   /* a deaf player of 2.1.1 has no name and no port: not to be seen */
            if (!rnd(10)) leonida_starts();
            int64_t stay = rnd(4) ? rnd(12000) : 100000 + rnd(50000);
            home(stay);
            assert(loads - l <= 1 + (stops - s0));                                     /* one a stay, one more after a stop of ours */
            if (stay >= 100000 && setting && loader_up && !loader_eats && pl.kind != FOREIGN && !alive(other.from, other.to) && T - other.to > 50000) assert(pl.kind == OURS);
            if (stay >= 100000 && !setting) assert(pl.kind != OURS);
            if (!was) assert(loads == l);
            int ready = pl.kind == OURS && T >= pl.from && T >= pl.deaf_to;
            if (rnd(6)) {
                int on = setting; games++; if (!rnd(6)) setting = !setting;             /* the row counts from the next start */
                int dies = !rnd(10); if (dies) pl.kind = pl.kind == FOREIGN ? FOREIGN : NOBODY;
                game(1000 * (1 + rnd(90)), on);
                if (on && ready && !dies && gta.to - gta.from > 16000) { assert(attached_this == PLAYER_OURS); with_radio++; }
            }
        }
    }
    printf("%d days, %d games, %d with the player there, no start in any\n", days, games, with_radio);
}
int main(int argc, char **argv) {
    (void)argv; verbose = argc > 1;
    snprintf(g_cfg_path, sizeof g_cfg_path, "/tmp/test_player.%d", (int)getpid());
    names(); named_cases();
    if (!verbose) random_days(3000);
    remove(g_cfg_path);
    return 0;
}
