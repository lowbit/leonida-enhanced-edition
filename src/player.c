/* Leonida Enhanced Edition: the start and the end of the radio player's process, and the talk with it (see player.h).

   A new process is loaded by the console's ELF loader, whose work in the kernel is the likeliest cause of two crashes of the
   whole console on 2026-12-23, both at a moment when much else was going on. So the player is loaded once, on the home screen
   and at a quiet moment, stays for every start of GTA VI, and is told by messages which game to play for. load_player is the
   only place in Leonida that starts anything, and player_home the only one that calls it. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include "leonida.h"
#include "player.h"
#include "proc_list.h"
#include "vi_radio_elf.h"

#define LOADER_PORT  9021
#define QUIET_MS     5000                    /* no process on the console is younger, and Leonida has run for as long */
#define CLOSED_MS    20000                   /* so long after GTA VI or another game was last there */
#define TELL_MS      60000                   /* the wait for such a moment is said after this long. It goes on: nothing is loaded in a busy one */
/* A process called eboot.bin is a game or an app. The console's own (NPXS...) do not count, nor one without a title ID: that of a game
   can be read. YouTube is what the jailbreak starts from and can stay open: it counts only until it is this old. All other apps count,
   because they look like a game from here. */
#define HOST_TITLE   "PPSA01650"
#define HOST_MS      30000
#define ANSWER_MS    15000                   /* the time a new player has to answer */
#define STOP_MS      10000                   /* the time a player that was told to end has for it */

/* ------------------------------------------------------------ messages (UDP on 127.0.0.1) */
static struct sockaddr_in local(int port) {
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return a;
}
static int send_cmd(int s, const char *cmd) {
    struct sockaddr_in a = local(PLAYER_CTL_PORT);
    return sendto(s, cmd, strlen(cmd), 0, (struct sockaddr *)&a, sizeof a) < 0 ? -1 : 0;
}
void player_cmd(const char *cmd) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return;
    send_cmd(s, cmd);
    close(s);
}
static int answer(int s, char *b, size_t sz) {   /* never waits; 1 = there was one */
    ssize_t n = s < 0 ? -1 : recv(s, b, sz - 1, MSG_DONTWAIT);
    if (n <= 0) return 0;
    b[n] = 0;
    return 1;
}
/* The last "hello" and what came back. A new socket for each: rest mode can leave an old one dead. */
static struct { int s, unanswered, ours, in_game; int64_t heard; } g_talk = { .s = -1 };
static void hear(void) {
    char b[128], id[32], state[8]; int proto;
    while (answer(g_talk.s, b, sizeof b))
        if (sscanf(b, PLAYER_HELLO " %d %31s %7s", &proto, id, state) == 3) {
            g_talk.heard = now_ms(); g_talk.unanswered = 0;
            g_talk.ours = proto == PLAYER_PROTO && !strcmp(id, PLAYER_ID);
            g_talk.in_game = !strcmp(state, "game");
        }
}
static void hello(void) {
    if (g_talk.s >= 0) close(g_talk.s);
    if ((g_talk.s = socket(AF_INET, SOCK_DGRAM, 0)) < 0) return;
    send_cmd(g_talk.s, "hello");
    g_talk.unanswered++;
}

/* ------------------------------------------------------------ the console's processes */
static int is_player(const struct kinfo_proc *ki, void *arg) { (void)arg; return !strcmp(ki->ki_comm, PLAYER_NAME); }
static int named(void) { return proc_each(is_player, NULL) == 1; }
static int lock_held(void) {                 /* also by a player of 2.1.1 or before, or another mod's */
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
    struct sockaddr_in a = local(PLAYER_LOCK_PORT);
    int held = bind(s, (struct sockaddr *)&a, sizeof a) != 0;
    close(s); return held;
}
struct ages { struct timeval now; int64_t any; int host; char game[16]; };   /* the youngest process in ms; YouTube has just
                                                started; a game that runs, "" = none */
static int look_at(const struct kinfo_proc *ki, void *arg) {
    struct ages *a = arg; char title[16];
    int64_t age = (int64_t)(a->now.tv_sec - ki->ki_start.tv_sec) * 1000 + (a->now.tv_usec - ki->ki_start.tv_usec) / 1000;
    int known = ki->ki_start.tv_sec && age >= 0;           /* no start time, or the clock was set since */
    if (known && age < a->any) a->any = age;
    if (strncmp(ki->ki_comm, "eboot.bin", 9) || title_of(ki->ki_pid, title) || !strncmp(title, "NPXS", 4)) return 0;
    if (strcmp(title, HOST_TITLE)) memcpy(a->game, title, 10);
    else if (known && age < HOST_MS) a->host = 1;
    return 0;
}

/* ------------------------------------------------------------ the home screen */
static struct {
    int64_t begin, next, loaded, stopped;    /* this stay: its begin, the next look, when the player was loaded, told to stop */
    int64_t free_at, asked;                  /* no load before this; since when one is wanted and missing */
    int answered;                            /* the loaded one did, so what it does later is no failed start */
    int first, done, failed;                 /* first: main.c tells the player of the game itself when all is ready */
} g_home;

static uint32_t fnv32(const unsigned char *b, unsigned n) { uint32_t h = 2166136261u; for (unsigned i = 0; i < n; i++) { h ^= b[i]; h *= 0x01000193u; } return h; }
static int g_missed;                         /* the last game had no player: say when there is one */
/* The loader is on this console, so it takes a connection at once or something is wrong with it. */
static int loader_connect(int s) {
    struct sockaddr_in a = local(LOADER_PORT);
    int fl = fcntl(s, F_GETFL, 0), err = 0; socklen_t n = sizeof err;
    if (fl < 0 || fcntl(s, F_SETFL, fl | O_NONBLOCK) < 0) return -1;
    if (connect(s, (struct sockaddr *)&a, sizeof a)) {
        struct pollfd p = { .fd = s, .events = POLLOUT };
        if (errno != EINPROGRESS || poll(&p, 1, 500) != 1 || getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &n) || err) return -1;
    }
    return fcntl(s, F_SETFL, fl) < 0 ? -1 : 0;
}
static int load_player(void) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct timeval most = { .tv_sec = 2 };   /* a loader that hangs must not keep Leonida from seeing the game start */
    if (s >= 0) setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &most, sizeof most);
    if (s < 0 || loader_connect(s)) {
        lg("Radio player: the loader on 127.0.0.1:%d is not reachable, not started", LOADER_PORT);
        if (s >= 0) close(s);
        return -1;
    }
    size_t off = 0;
    while (off < vi_radio_elf_len) {
        ssize_t k = send(s, vi_radio_elf + off, vi_radio_elf_len - off, MSG_NOSIGNAL);
        if (k <= 0) break;
        off += (size_t)k;
    }
    close(s);
    lg("Radio player: vi-radio.elf sent to the loader (%u of %u bytes, fnv1a32 %08x = the unmodified file, see build output)",
       (unsigned)off, vi_radio_elf_len, fnv32(vi_radio_elf, vi_radio_elf_len));
    return off == vi_radio_elf_len ? 0 : -1;
}
/* "Custom radio" as settings.txt has it for the next game; before the first game after VI-Patch its file counts (main.c
   takes it over then). Read again only when the file changed. */
static int setting_on(void) {
    static struct stat was; static int on;
    struct stat st; const char *path = CFG;
    if (stat(path, &st) && stat(path = OLD_DIR "/vipatch.txt", &st)) { memset(&was, 0, sizeof was); return on = 0; }
    if (st.st_mtime == was.st_mtime && st.st_size == was.st_size) return on;
    FILE *f = fopen(path, "r"); char b[256], key[64]; int v;
    if (!f) return on;
    was = st; on = 0;
    while (fgets(b, sizeof b, f))
        if (sscanf(b, " %63[^=#]=%d", key, &v) == 2) {
            size_t n = strlen(key);
            while (n && (key[n - 1] == ' ' || key[n - 1] == '\t')) key[--n] = 0;
            if (!strcasecmp(key, "Custom radio")) on = v != 0;
        }
    fclose(f);
    return on;
}
void player_home_begin(int first, int after_game) {
    memset(&g_home, 0, sizeof g_home);
    g_home.begin = now_ms(); g_home.free_at = g_home.begin + (after_game ? CLOSED_MS : QUIET_MS);
    g_home.first = first;
    g_talk.heard = 0; g_talk.unanswered = 0;
}
static int done(void) { g_home.done = 1; return 1; }
static int fail(const char *what, const char *why) {   /* what: for the player of the game */
    if (!g_home.failed) {
        lg("Radio player: %s. Not tried again before the next game has closed", why);
        notify("Custom radio will not play in the next GTA VI: its player %s. If it happens again, restart the console.", what);
    }
    g_home.failed = 1;
    return done();
}
static void stop_player(const char *why) {
    if (g_home.stopped && now_ms() - g_home.stopped < STOP_MS) return;
    g_home.stopped = now_ms(); g_home.loaded = 0; g_home.answered = 0;
    lg("Radio player: told to end: %s", why);
    player_cmd("stop");
}
int player_home(void) {
    hear();
    int64_t now = now_ms();
    if (now < g_home.next) return g_home.done;
    g_home.next = now + 1000;
    int want = setting_on();
    if (g_talk.heard && now - g_talk.heard < 2500) {       /* a player that knows this protocol, or a later one */
        hello();
        if (!want) { stop_player("Custom radio is off"); return done(); }
        if (!g_talk.ours) { stop_player("it is from another build of Leonida"); return g_home.done; }
        if (g_talk.in_game) player_cmd("detach");          /* Leonida was not there when its game closed */
        int new = g_home.loaded && !g_home.answered;
        if (!g_home.done || g_home.failed) {
            if (new) lg("Radio player: ready, %lld ms after it was sent to the loader", (long long)(now - g_home.loaded));
            else lg("Radio player: still there, kept");
            if (!g_home.first && (new || g_missed || g_home.failed)) notify("Custom radio is ready. Start GTA VI now.");
        }
        g_home.answered = 1; g_home.failed = 0; g_home.asked = 0; g_missed = 0;
        return done();
    }
    hello();
    int ours = named();
    if (ours || lock_held()) {               /* one that does not answer (yet) */
        if (!want || g_home.failed) return done();
        g_home.done = 0;
        if (ours) {                          /* it opens its port again when it hears nothing for a while (after rest mode) */
            if (g_home.loaded && !g_home.answered ? now - g_home.loaded < ANSWER_MS : g_talk.unanswered <= 30) return 0;
            return fail("does not answer", "it runs, but does not answer");
        }
        if (g_talk.unanswered <= 5 || (g_home.loaded && now - g_home.loaded < ANSWER_MS)) return 0;
        if (g_home.stopped && now - g_home.stopped >= STOP_MS) {
            lg("Radio player: another program holds port %d and stays: left to play for GTA VI", PLAYER_LOCK_PORT);
            g_home.failed = 1;
            return done();
        }
        stop_player("it is from an older Leonida or another mod");
        return 0;
    }
    if (!want) g_home.asked = 0;
    if (!want || g_home.failed) return done();
    if (g_home.loaded && g_home.answered) return fail("has ended", "it has ended");
    if (g_home.loaded) return now - g_home.loaded < ANSWER_MS ? 0 : fail("did not start", "it was sent to the loader, but does not run");
    if (!g_home.asked) { g_home.asked = now; g_home.done = 0; }
    struct ages a = { .any = INT64_MAX };
    gettimeofday(&a.now, NULL);
    int blind = proc_each(look_at, &a) < 0;
    if (a.game[0]) g_home.free_at = now + CLOSED_MS;       /* not while one runs, and not right after it */
    if (blind || a.host || a.any < QUIET_MS || now < g_home.free_at) {
        if (now - g_home.asked < TELL_MS || g_home.done) return g_home.done;
        lg("Radio player: not started yet, no quiet moment for %d s: %s%s, the youngest process is %lld ms old", TELL_MS / 1000,
           a.game[0] ? "open: " : "no game or app is open", a.game, (long long)a.any);
        notify(a.game[0] ? "Custom radio waits until the game or app that is open is closed. Close it and wait for the message that Custom radio is ready."
                         : "Custom radio waits for a quiet moment to start its player. There is a message when it is ready.");
        g_home.first = 0;
        return done();
    }
    lg("Radio player: started now: Custom radio is on, no player and no game runs, %lld s on the home screen, the youngest process is %lld ms old",
       (long long)(now - g_home.begin) / 1000, (long long)(a.any == INT64_MAX ? -1 : a.any));
    g_home.loaded = now; g_home.answered = 0;
    return load_player() ? fail("did not start", "the loader did not take it") : 0;
}

/* ------------------------------------------------------------ in a game */
static int g_with;                           /* who plays for this game (PLAYER_...) */
static int attach(pid_t pid, uint64_t state, uint64_t song, uint64_t clock) {
    char msg[128], want[32], b[128];
    int64_t t = now_ms();
    g_with = PLAYER_NONE;
    if (!named() && !lock_held()) {
        lg("Radio player: none runs. It is only started on the home screen, so Custom radio is not in this game");
        return PLAYER_NONE;
    }
    int s = socket(AF_INET, SOCK_DGRAM, 0), n = (int)(t & 0x7fffffff);
    snprintf(msg, sizeof msg, "attach %d %d %llx %llx %llx", n, (int)pid, (unsigned long long)state, (unsigned long long)song,
             (unsigned long long)clock);
    snprintf(want, sizeof want, "attached %d", n);
    for (int i = 0; s >= 0 && i < 100 && !g_with; i++) {   /* 2 s at most; the number makes a repeated message harmless */
        if (i % 10 == 0) send_cmd(s, msg);
        usleep(20000);
        while (answer(s, b, sizeof b)) if (!strcmp(b, want)) g_with = PLAYER_OURS;
    }
    if (s >= 0) close(s);
    if (g_with) lg("Radio player: attached to this game (pid %d) after %lld ms, no process started", (int)pid, (long long)(now_ms() - t));
    else if (named()) lg("Radio player: it runs, but does not answer. Custom radio is not in this game");
    else {
        g_with = PLAYER_OTHER;
        lg("Radio player: the one that runs is from an older Leonida or another mod: used as it is in this game");
    }
    g_talk.unanswered = 0;
    return g_with;
}
int player_attach(pid_t pid, uint64_t state, uint64_t song, uint64_t clock) {
    int who = attach(pid, state, song, clock);
    g_missed = who == PLAYER_NONE;
    return who;
}
int player_gone(void) {
    static int64_t next;
    if (g_with != PLAYER_OURS || now_ms() < next) return 0;
    next = now_ms() + 5000;
    hear();
    if (g_talk.unanswered < 3) { hello(); return 0; }      /* it may be reading a slow USB drive */
    if (named() || lock_held()) { hello(); return 0; }
    g_with = PLAYER_NONE; g_missed = 1;
    lg("Radio player: it has ended. Not started again while GTA VI runs");
    return 1;
}
