/* player.c against a stand-in for the console: no process is ever started between a launch of GTA VI and its end, never next to
   another game's start, never a second one; none runs with Custom radio off; and it comes back when it has ended. Named cases,
   then random days with starts, closes, crashes, rest mode, other games, settings, Leonida loaded again and older players. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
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
struct kinfo_proc { int ki_pid; char ki_comm[20], ki_tdname[17]; struct timeval ki_start; };
#define LEONIDA_PROC_LIST_H
#define PLAYER_ID "abc"
enum kind { NOBODY, OURS, OTHER_BUILD, OLD, FOREIGN };       /* OLD: 2.1.1, knows "stop" only; FOREIGN: does not stop */
static int64_t T;                                            /* ms */
static struct { int64_t from, to; } gta, other, misc;        /* processes: alive when from <= T < to */
static struct { enum kind kind; int64_t from; int game, attach_n; int64_t deaf_to; } pl;
static int loader_up, loader_eats, loads, stops, setting, verbose;
static char last_note[512];
static int alive(int64_t from, int64_t to) { return from <= T && T < to; }
static int proc_each(int (*each)(const struct kinfo_proc *, void *), void *arg) {
    struct kinfo_proc k[5]; int n = 0; memset(k, 0, sizeof k);
#define P(comm, name, at) (k[n].ki_pid = n + 1, strcpy(k[n].ki_comm, comm), strcpy(k[n].ki_tdname, name), \
                           k[n].ki_start.tv_sec = 1000000 + (at) / 1000, k[n].ki_start.tv_usec = (at) % 1000 * 1000, n++)
    P("SceShellUI", "", -1000000);
    if (alive(gta.from, gta.to)) P("eboot.bin", "", gta.from);
    if (alive(other.from, other.to)) P("eboot.bin", "", other.from);
    if (alive(misc.from, misc.to)) P("payload.elf", "payload.elf", misc.from);
    if (pl.kind && pl.from <= T) P("payload", pl.kind <= OTHER_BUILD ? "leonida-radio" : "payload.elf", pl.from);
    for (int i = 0; i < n; i++) { int r = each(&k[i], arg); if (r) return r; }
    return 0;
}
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
    if (!loader_up) return -1;
    /* the rule */
    assert(!alive(gta.from, gta.to));
    assert(!(alive(other.from, other.to) && T - other.from < 30000));
    assert(!pl.kind); assert(setting);
    loads++;
    return 0;
}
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
    int k; if (!strcmp(c, "stop")) { stops++; if (pl.kind != FOREIGN) pl.kind = NOBODY; return (ssize_t)n; }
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
static FILE *f_fopen(const char *p, const char *m) {
    (void)p; (void)m; FILE *f = fopen(g_cfg_path, "w+"); assert(f);
    fprintf(f, "# Custom radio=%d\nGore=1\n custom Radio \t= %d\nCustom radio volume=%d\n", !setting, setting, !setting); rewind(f); return f;
}
#define socket f_socket
#define close f_close
#define setsockopt f_setsockopt
#define bind f_bind
#define connect f_connect
#define send f_send
#define sendto f_sendto
#define recv f_recv
#define usleep f_usleep
#define clock_gettime f_clock
#define gettimeofday f_tod
#define stat(p, s) f_stat(p, s)
#define fopen f_fopen
#include "player.c"
#undef stat
#undef fopen
void lg(const char *f, ...) { va_list a; if (!verbose) return; va_start(a, f); printf("%9.2f ", T / 1000.0); vprintf(f, a); puts(""); va_end(a); }
void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); lg("NOTE %s", last_note); }

/* ---- main.c and the core, as far as they use player.c */
static int told, with, attached_this;
static void leonida_starts(void) {
    memset(&g_home, 0, sizeof g_home); if (g_talk.s >= 0) f_close(g_talk.s);
    memset(&g_talk, 0, sizeof g_talk); g_talk.s = -1; g_with = 0;
    told = alive(gta.from, gta.to); with = 0;
}
static void home(int64_t ms) {                               /* the game does not run: ms of waiting, or until it starts */
    player_home_begin(!told);
    for (int64_t end = T + ms; T < end && !alive(gta.from, gta.to); T += 20) if (player_home()) told = 1;
}
static void game(int64_t ms, int on) {                       /* GTA VI starts now and runs so long */
    int l = loads; gta.from = T; gta.to = T + ms; with = 0; attached_this = 0;
    for (int s = 0; T < gta.to; s++) {
        if (s == 15 && on) { with = player_attach(7, 1, 2, 3); attached_this = with; }
        if (with == PLAYER_OURS && player_gone()) with = 0;
        T += 1000;
    }
    if (with) player_cmd(with == PLAYER_OURS ? "detach" : "pause");
    assert(loads == l);
}
static void fresh(void) {
    memset(&pl, 0, sizeof pl); gta.from = gta.to = other.from = other.to = misc.from = misc.to = 0;
    loader_up = setting = 1; loader_eats = loads = stops = 0; last_note[0] = 0; T += 1000000; leonida_starts();
}
#define SAY(x) do { if (verbose) puts("-- " x); } while (0)

static void named_cases(void) {
    fresh(); SAY("three games, one load");
    home(20000); assert(loads == 1 && pl.kind == OURS && told && !last_note[0]);   /* main.c says it */
    for (int i = 0; i < 3; i++) { game(60000, 1); assert(attached_this == PLAYER_OURS && with == PLAYER_OURS); home(20000); assert(!pl.game); }
    assert(loads == 1 && stops == 0);
    SAY("Leonida loaded again: the same player is kept"); leonida_starts(); home(5000); assert(loads == 1 && told && !stops);
    SAY("another build's player is replaced on the home screen"); pl.kind = OTHER_BUILD; home(20000); assert(loads == 2 && stops == 1 && pl.kind == OURS);
    SAY("in a game it is used"); pl.kind = OTHER_BUILD; leonida_starts(); game(60000, 1); assert(attached_this == PLAYER_OURS && loads == 2);
    SAY("switched off: it ends"); setting = 0; home(20000); assert(!pl.kind && loads == 2);
    SAY("off: nothing is started"); game(60000, 0); home(200000); assert(loads == 2);
    SAY("on, off and on again on the home screen"); player_home_begin(0);
    for (int i = 0; i < 3; i++) { setting = i != 1; for (int k = 0; k < 1500; k++) { player_home(); T += 20; } assert(pl.kind == (i == 1 ? NOBODY : OURS)); }
    assert(loads == 4); setting = 0; home(20000); loads = 2; last_note[0] = 0;
    SAY("switched on in the game: ready after it, and said"); last_note[0] = 0; gta.from = T; gta.to = T + 30000; setting = 1; game(30000, 0);
    home(20000); assert(loads == 3 && strstr(last_note, "ready"));

    fresh(); SAY("no quiet: another payload every second, given up waiting after 30 s");
    player_home_begin(1); int64_t t0 = T;
    while (!loads && T < t0 + 100000) { misc.from = T / 1000 * 1000; misc.to = T + 100000; player_home(); T += 20; }
    assert(loads == 1 && T - t0 >= 30000 && T - t0 < 33000);
    fresh(); SAY("payloads of the autoload behind Leonida: 5 s after the last one"); misc.from = T + 3000; misc.to = T + 999999; t0 = T;
    player_home_begin(1); while (!loads) { player_home(); T += 20; } assert(T - t0 >= 8000 && T - t0 < 10000);
    fresh(); SAY("another game starts: 30 s, however long it takes"); player_home_begin(1); t0 = T;
    while (T < t0 + 90000) { if ((T - t0) % 25000 == 0) { other.from = T; other.to = T + 999999; } player_home(); T += 20; } assert(!loads);
    while (!loads) { player_home(); T += 20; }

    fresh(); SAY("GTA VI before the player is ready: none in this game, then it is"); home(3000); assert(!loads && !told);
    game(60000, 1); assert(!attached_this && !loads); home(20000); assert(loads == 1 && told); game(60000, 1); assert(attached_this == PLAYER_OURS);
    fresh(); SAY("Leonida loaded in a running game"); gta.from = T - 60000; gta.to = T + 100000; leonida_starts(); game(60000, 1);
    assert(!attached_this && !loads && told); home(20000); assert(loads == 1 && strstr(last_note, "ready"));

    fresh(); SAY("the player ends in the game: noticed, not started there, once at home"); home(20000); gta.from = T; gta.to = T + 90000;
    for (int s = 0; s < 90; s++) { if (s == 15) assert(player_attach(7, 1, 2, 3) == PLAYER_OURS); if (s == 30) pl.kind = NOBODY; if (s >= 15 && player_gone()) with = -1; T += 1000; }
    assert(with == -1 && loads == 1); home(20000); assert(loads == 2 && pl.kind == OURS);
    SAY("it ends at home, again and again: one load a stay"); pl.kind = NOBODY; home(100000); assert(loads == 3); pl.kind = NOBODY;
    for (int64_t e = T + 100000; T < e; T += 20) { player_home(); pl.kind = NOBODY; } assert(loads == 3 && strstr(last_note, "did not start"));

    fresh(); SAY("the loader takes it and nothing runs"); loader_eats = 1; home(100000); assert(loads == 1 && told && strstr(last_note, "did not start"));
    fresh(); SAY("no loader"); loader_up = 0; home(100000); assert(!loads && told && strstr(last_note, "did not start"));

    fresh(); SAY("a player of 2.1.1 at home: told to end, then ours"); pl.kind = OLD; home(40000); assert(stops == 1 && loads == 1 && pl.kind == OURS);
    fresh(); SAY("a player of 2.1.1 in a game: used, replaced after it"); pl.kind = OLD; gta.from = T - 9; gta.to = T + 9; leonida_starts(); game(60000, 1);
    assert(attached_this == PLAYER_OTHER && !stops); home(40000); assert(loads == 1 && pl.kind == OURS);
    fresh(); SAY("another mod's player that stays"); pl.kind = FOREIGN; home(60000); assert(!loads && stops == 1 && told); game(60000, 1); assert(attached_this == PLAYER_OTHER);
    SAY("with the radio off it is not touched"); setting = 0; stops = 0; home(60000); assert(!stops);

    fresh(); SAY("rest mode: deaf for a while, no second one, no message"); home(20000); last_note[0] = 0; pl.deaf_to = T + 12000; home(60000);
    assert(loads == 1 && !stops && !last_note[0]);
    SAY("deaf in a game"); gta.from = T; gta.to = T + 90000; assert(player_attach(7, 1, 2, 3)); pl.deaf_to = T + 40000;
    for (int s = 0; s < 80; s++) { assert(!player_gone()); T += 1000; }
    SAY("hangs for good"); gta.to = T; pl.deaf_to = INT64_MAX; home(60000); assert(loads == 1 && strstr(last_note, "did not start"));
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
            if (!rnd(5)) { other.from = T + rnd(20000); other.to = other.from + rnd(100000); }
            if (!rnd(3)) { misc.from = T + rnd(8000); misc.to = misc.from + rnd(9000); }
            if (!rnd(12) && pl.kind <= OTHER_BUILD) pl.deaf_to = T + rnd(15000);   /* a deaf player of 2.1.1 has no name and no port: not to be seen */
            if (!rnd(10)) leonida_starts();
            int64_t stay = rnd(4) ? rnd(12000) : 100000 + rnd(50000);
            home(stay);
            assert(loads - l <= 1 + (stops - s0));                                     /* one a stay, one more after a stop of ours */
            if (stay >= 100000 && setting && loader_up && !loader_eats && pl.kind != FOREIGN && !other.to) assert(pl.kind == OURS);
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
    named_cases();
    if (!verbose) random_days(3000);
    remove(g_cfg_path);
    return 0;
}
