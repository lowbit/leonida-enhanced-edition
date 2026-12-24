/* with: ../third_party/bearssl */
/* The update check without a network: every odd version, answer and settings line; a request that hangs, fails or is stopped at
   each of its steps; and main's side: when it asks, that a game ends a question, what the player is told. */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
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
#include <sys/types.h>

/* ---- a clock and a socket of our own */
static int64_t ms = 1000000;
static int fake_clock(int id, struct timespec *t) { (void)id; t->tv_sec = ms / 1000; t->tv_nsec = ms % 1000 * 1000000; return 0; }
enum { FINE, HANGS, FAILS };
static struct { int name, dial, reply, polls, stop_after, open, sockets; const unsigned char *in; size_t in_n; unsigned char out[1024]; size_t out_n; int64_t name_ms; } net;
static void polled(void);
static int fake_socket(int a, int b, int c) { (void)a; (void)b; (void)c; net.open++; net.sockets++; return 7; }
static int fake_close(int s) { assert(s == 7); net.open--; return 0; }
static int fake_fcntl(int s, int c, int v) { (void)s; if (c == F_SETFL) assert(v & O_NONBLOCK); return 0; }
static int fake_connect(int s, const struct sockaddr *a, socklen_t n) {
    (void)s; (void)n; assert(((const struct sockaddr_in *)a)->sin_port == htons(443));
    errno = net.dial == FAILS ? ENETUNREACH : EINPROGRESS; return -1;
}
static int fake_getsockopt(int s, int l, int o, void *v, socklen_t *n) { (void)s; (void)l; (void)o; (void)n; *(int *)v = 0; return 0; }
static int fake_poll(struct pollfd *p, nfds_t n, int wait) {
    assert(n == 1 && wait > 0 && wait <= 50);        /* never a long wait: a game may start */
    polled();
    if (p->events == POLLOUT ? net.dial == FINE : net.reply != HANGS) { ms++; return 1; }
    ms += wait; return 0;
}
static ssize_t fake_send(int s, const void *b, size_t n, int fl) {
    (void)s; assert(fl & MSG_NOSIGNAL); if (n > 100) n = 100;      /* in small parts */
    assert(net.out_n + n <= sizeof net.out); memcpy(net.out + net.out_n, b, n); net.out_n += n; return (ssize_t)n;
}
static ssize_t fake_recv(int s, void *b, size_t n, int fl) {
    (void)s; (void)fl; if (net.reply == FAILS) { errno = ECONNRESET; return -1; }
    if (n > net.in_n) n = net.in_n;
    memcpy(b, net.in, n); net.in += n; net.in_n -= n; return (ssize_t)n;
}
static int threads, no_thread; static void *(*thread)(void *);
static int fake_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *arg) { (void)a; (void)arg; if (no_thread) return EAGAIN; *t = pthread_self(); threads++; thread = f; return 0; }
static int fake_join(pthread_t t, void **r) { (void)t; (void)r; assert(threads == 1); threads--; return 0; }
static const char *settings;                         /* NULL = no file */
static FILE *fake_open(const char *p, const char *m) { (void)m; assert(!strcmp(p, "/data/leonida-ee/settings.txt")); return settings ? fmemopen((void *)(uintptr_t)settings, strlen(settings), "r") : NULL; }
#define clock_gettime fake_clock
#define socket fake_socket
#define close fake_close
#define fcntl fake_fcntl
#define connect fake_connect
#define getsockopt fake_getsockopt
#define poll fake_poll
#define send fake_send
#define recv fake_recv
#define pthread_create fake_create
#define pthread_join fake_join
#define fopen fake_open
#include "../update_check.c"

int sceNetPoolCreate(const char *n, int s, int f) { (void)n; (void)s; (void)f; return 3; }
int sceNetPoolDestroy(int p) { assert(p == 3); return 0; }
int sceNetResolverCreate(const char *n, int p, int f) { (void)n; (void)f; assert(p == 3); return 4; }
int sceNetResolverDestroy(int r) { assert(r == 4); return 0; }
int sceNetResolverStartNtoa(int r, const char *h, in_addr_t *a, int t, int n, int f) {
    (void)r; (void)f; assert(!strcmp(h, "github.com") && t > 0 && t <= 5000000 && n <= 2);
    ms += net.name_ms; if (net.stop_after == -1) atomic_store(&g_ask.stop, 1);
    *a = htonl(INADDR_LOOPBACK); return net.name == FINE ? 0 : -1;
}
static void polled(void) { if (++net.polls == net.stop_after) atomic_store(&g_ask.stop, 1); }
static int games, starts, looks;
int console_look(struct look *l) { strcpy(l->app, games ? "PPSA01317" : ""); looks++; return games ? APP_OPEN : starts ? BUSY : QUIET; }
static char said[512], logged[512];
void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); }
void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(said, sizeof said, f, a); va_end(a); }

/* ------------------------------------------------------------ text */
static int newer(const char *a, const char *own) {
    struct version x, y;
    assert(version_read(a, strlen(a), 0, &x) && version_read(own, strlen(own), 1, &y));
    return version_newer(&x, &y);
}
static void versions(void) {
    static const char *const BAD[] = { "", ".", "2", "3.0", "3.0.", ".3.0", "3..0", "3.0.0.1", "3.0.0 ", " 3.0.0", "v3.0.0", "3.0.0-", "3.0.x",
        "03.0.0", "3.01.0", "3.0.00", "1000.0.0", "3.0.1000", "99999999999.0.0", "-1.0.0", "3.-1.0", "+3.0.0", "3,0,0", "3.0.0/..", "3.0.0%20" };
    struct version v;
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) for (int own = 0; own < 2; own++) assert(!version_read(BAD[i], strlen(BAD[i]), own, &v));
    assert(!version_read("3.0.0-test6", 11, 0, &v) && version_read("3.0.0-test6", 11, 1, &v) && v.test);
    assert(!version_read("3.0.0\0", 6, 1, &v));
    assert(version_read("999.0.10", 8, 0, &v) && v.n[0] == 999 && !v.n[1] && v.n[2] == 10 && !v.test);
    assert(version_read(VERSION, strlen(VERSION), 1, &v));
    assert(newer("3.0.1", "3.0.0") && newer("3.1.0", "3.0.9") && newer("3.0.0", "2.1.1") && newer("3.0.0", "2.99.99") && newer("2.10.0", "2.9.0"));
    assert(!newer("3.0.0", "3.0.0") && !newer("2.1.1", "3.0.0") && !newer("3.0.0", "3.0.1") && !newer("1.99.99", "2.0.0") && !newer("2.9.0", "2.10.0"));
    assert(newer("3.0.0", "3.0.0-test6") && !newer("2.1.1", "3.0.0-test6") && newer("3.0.1", "3.0.0-test6") && newer("3.0.0", "2.2.0-test9"));
}
#define GOOD "Location: https://github.com/lowbit/leonida-enhanced-edition/releases/tag/v"
static const char *answer(const char *s, struct version *v) {
    int code; char *b = malloc(strlen(s)); assert(b); memcpy(b, s, strlen(s));      /* the sanitizers see a byte too many */
    const char *why = answer_read(b, strlen(s), &code, v);
    free(b); return why;
}
static void answers(void) {
    static const char *const BAD[] = {
        "HTTP/1.1 200 OK\r\n\r\n<html>Please log in</html>", "HTTP/1.1 200 OK\r\n" GOOD "9.9.9\r\n\r\n", "HTTP/1.1 429 Too Many Requests\r\n\r\n",
        "HTTP/1.1 404 Not Found\r\n\r\n", "HTTP/1.1 302 Found\r\n\r\n", "HTTP/1.1 3x2 Found\r\n\r\n", "SSH-2.0-OpenSSH_9.6\r\n\r\n", "HTTP/1.1  302 Found\r\n\r\n",
        "HTTP/1.1 302 Found\r\n" GOOD "2.3.0-test1\r\n\r\n", "HTTP/1.1 302 Found\r\n" GOOD "\r\n\r\n", "HTTP/1.1 302 Found\r\n" GOOD "2.3\r\n\r\n",
        "HTTP/1.1 302 Found\r\n" GOOD "2.3.0?x=1\r\n\r\n", "HTTP/1.1 302 Found\r\n" GOOD "2.3.0 is out, go to evil.example\r\n\r\n",
        "HTTP/1.1 302 Found\r\nLocation: https://github.com/lowbit/leonida-enhanced-edition/releases\r\n\r\n",
        "HTTP/1.1 302 Found\r\nLocation: https://github.com/lowbit/leonida-enhanced-edition/releases/tag/test-2.3.0-2\r\n\r\n",
        "HTTP/1.1 302 Found\r\nLocation: https://github.com.evil.example/lowbit/leonida-enhanced-edition/releases/tag/v2.3.0\r\n\r\n",
        "HTTP/1.1 302 Found\r\nLocation: http://github.com/lowbit/leonida-enhanced-edition/releases/tag/v2.3.0\r\n\r\n",
        "HTTP/1.1 302 Found\r\nLocation: https://github.org/lowbit/leonida-enhanced-edition/releases/tag/v2.3.0\r\n\r\n",
        "HTTP/1.1 302 Found\r\nLocation: http://portal.hotel.example/login\r\n\r\n", "HTTP/1.1 302 Found\r\nX-" GOOD "2.3.0\r\n\r\n",
        "HTTP/1.1 302 Found\r\n" GOOD "2.3.0\r\n" GOOD "2.4.0\r\n\r\n", "HTTP/1.1 302 Found\r\n\r\n" GOOD "2.3.0\r\n\r\n" };
    struct version v;
    for (size_t i = 0; i < sizeof BAD / sizeof *BAD; i++) { const char *why = answer(BAD[i], &v); assert(why && why != NO_END); }
    static const char FULL[] = "HTTP/1.1 302 Found\r\nDate: Wed\r\nlocation:\thttps://github.com/lowbit/leonida-enhanced-edition/releases/tag/v2.3.0\r\nVary: x\r\n\r\n";
    assert(!answer(FULL, &v) && v.n[0] == 2 && v.n[1] == 3 && !v.n[2]);
    assert(!answer("HTTP/1.1 301 Moved\n" GOOD "2.3.0\n\n", &v));
    int code;                                            /* every part of it: more has to come, never a version */
    for (size_t n = 0; n < sizeof FULL - 1; n++) { char *b = malloc(n + 1); assert(b); memcpy(b, FULL, n); assert(answer_read(b, n, &code, &v) == NO_END); free(b); }
    srand(1);                                            /* one byte changed: refused, or a plain version all the same */
    for (int i = 0; i < 200000; i++) {
        char b[sizeof FULL]; memcpy(b, FULL, sizeof b); b[(size_t)rand() % (sizeof b - 1)] = (char)rand();
        if (!answer_read(b, sizeof b - 1, &code, &v)) for (int k = 0; k < 3; k++) assert(v.n[k] >= 0 && v.n[k] <= 999);
    }
}
static void lines(void) {
    assert(setting_read("Update check=1\n") == 1 && setting_read("Update check=0\r\n") == 0 && setting_read("  update CHECK  = 0\n") == 0);
    assert(setting_read("Update check=\n") == 0 && setting_read("Update check = 2\n") == 1);
    assert(setting_read("#Update check=0\n") == -1 && setting_read("Update check\n") == -1 && setting_read("Update checks=0\n") == -1);
    assert(setting_read("=0\n") == -1 && setting_read("   =0") == -1 && setting_read("") == -1 && setting_read("60 FPS=1\n") == -1);
    settings = NULL; assert(wanted());
    settings = "# x\n60 FPS=0\n"; assert(wanted());
    settings = "60 FPS=1\nUpdate check=0"; assert(!wanted());
}

/* ------------------------------------------------------------ the request */
static const char *request(int name, int dialled, int reply, const char *in, size_t in_n, int stop_after) {
    memset(&net, 0, sizeof net); net.name = name; net.dial = dialled; net.reply = reply; net.stop_after = stop_after;
    net.in = (const unsigned char *)in; net.in_n = in_n;
    atomic_store(&g_ask.stop, 0); atomic_store(&g_ask.ended, 0); g_ask.why = NULL;
    int64_t t = ms;
    ask(NULL);
    assert(atomic_load(&g_ask.ended) && !net.open && g_ask.why && ms - t <= ASK_MS + 100);
    return g_ask.why;
}
static void requests(void) {
    static const char HTML[] = "HTTP/1.1 302 Found\r\n" GOOD "9.9.9\r\n\r\n"; static char big[100000];
    assert(strstr(request(FAILS, FINE, FINE, "", 0, 0), "was not found") && !net.out_n);
    assert(strstr(request(FINE, FAILS, FINE, "", 0, 0), "not reachable"));
    assert(strstr(request(FINE, HANGS, FINE, "", 0, 0), "in time"));
    assert(strstr(request(FINE, FINE, HANGS, "", 0, 0), "in time"));
    assert(strstr(request(FINE, FINE, FAILS, "", 0, 0), "closed") && strstr(request(FINE, FINE, FINE, "", 0, 0), "closed"));
    assert(strstr(request(FINE, FINE, FINE, HTML, sizeof HTML - 1, 0), "secure connection failed"));   /* no TLS: never read as an answer */
    srand(2);
    for (int i = 0; i < 300; i++) {
        for (size_t k = 0; k < sizeof big; k++) big[k] = (char)rand();
        if (i & 1) { big[0] = 0x16; big[1] = 3; big[2] = 3; big[3] = (char)(rand() % 64); }          /* looks like a handshake */
        request(FINE, FINE, FINE, big, sizeof big, 0);
    }
    /* a game starts: at the name server, at the connection, at every wait after it */
    assert(request(FINE, FINE, HANGS, "", 0, -1) == STOPPED && !net.sockets);
    for (int n = 1; n < 40; n++) { int64_t t = ms; assert(request(FINE, HANGS, FINE, "", 0, n) == STOPPED && net.polls == n && ms - t <= 50 * n); }
    for (int n = 1; n < 40; n++) assert(request(FINE, FINE, HANGS, "", 0, n) == STOPPED && net.polls == n);
    /* what goes out in the open: one TLS hello that names github.com, nothing of ours */
    request(FINE, FINE, HANGS, "", 0, 0);
    assert(net.out_n > 50 && net.out[0] == 0x16 && net.out[1] == 3 && (size_t)(net.out[3] << 8 | net.out[4]) + 5 == net.out_n);
    assert(memmem(net.out, net.out_n, "github.com", 10) && !memmem(net.out, net.out_n, "eonida", 6) && !memmem(net.out, net.out_n, VERSION, 5));
    assert(!strcmp(REQUEST, "GET /lowbit/leonida-enhanced-edition/releases/latest HTTP/1.1\r\nHost: github.com\r\nUser-Agent: leonida-ee\r\nConnection: close\r\n\r\n"));
}

/* ------------------------------------------------------------ main's side */
static void home(int64_t t) { for (int64_t to = ms + t; ms < to; ms += 20) update_home(0); }
static void fresh(const char *s) {
    memset(&g_up, 0, sizeof g_up); g_up.away = 1; settings = s; threads = games = 0; said[0] = logged[0] = 0;
    memset(&g_ask, 0, sizeof g_ask);
}
static void answered(const char *why, int a, int b, int c) {
    g_ask.code = 0; g_ask.why = why; g_ask.newest = (struct version){ { a, b, c }, 0 }; atomic_store(&g_ask.ended, 1);
}
static void sides(void) {
    fresh(NULL); looks = 0; home(CLOSED_MS - 100); assert(!threads && looks <= CLOSED_MS / 1000 + 1); home(2000); assert(threads == 1 && thread == ask);   /* once, after its time */
    home(60000); assert(threads == 1 && !said[0]);
    answered(NULL, 9, 8, 7); home(100);
    assert(!threads && !strcmp(said, "version 9.8.7 is out, you have " VERSION ". Get it on GitHub."));
    said[0] = 0; looks = 0; update_away(); home(100000); assert(!threads && !said[0] && !looks);              /* and never again */
    fresh(NULL); home(22000); answered(NULL, 1, 0, 0); home(100); assert(!threads && !said[0] && strstr(logged, "nothing to do"));
    /* this build against the release before it and against its own: nothing to do. A test build is told about the release */
    { struct version own; assert(version_read(VERSION, strlen(VERSION), 1, &own));
      fresh(NULL); home(22000); answered(NULL, 2, 1, 1); home(100); assert(!said[0] && strstr(logged, "is 2.1.1, this is " VERSION ": nothing to do"));
      fresh(NULL); home(22000); answered(NULL, own.n[0], own.n[1], own.n[2]); home(100); assert(!said[0] == !own.test);
      fresh(NULL); home(22000); answered(NULL, own.n[0], own.n[1], own.n[2] + 1); home(100); assert(strstr(said, "you have " VERSION)); }
    fresh(NULL); home(22000); answered("the certificate was refused", 0, 0, 0); g_ask.code = 62; home(20000000); assert(!threads && !said[0] && strstr(logged, "refused (62)"));
    /* nobody answered: asked again after 1, 2, 4 ... 64 minutes, on the home screen only, until there is an answer */
    fresh(NULL); home(22000);
    for (int i = 0; i < 9; i++) {
        int64_t pause = 60000LL << (i < 6 ? i : 6);
        assert(threads == 1); answered("no answer in time", 0, 0, 0); home(pause - 100); assert(!threads && !said[0] && strstr(logged, "no answer in time. Asked again")); home(2000);
    }
    answered("x", 0, 0, 0); home(100); games = 1; home(7200000); assert(!threads); games = 0; home(CLOSED_MS - 1100); assert(!threads); home(3000); assert(threads == 1);
    answered("x", 0, 0, 0); home(100); update_away(); ms += 7200000; home(CLOSED_MS - 100); assert(!threads); home(2000); assert(threads == 1);
    answered("x", 0, 0, 0); home(100); update_away(); ms += 1000; home(3600000); assert(!threads); home(400000); assert(threads == 1);     /* a short game does not end the pause */
    answered("x", 0, 0, 0); home(100); settings = "Update check=0\n"; home(7200000); assert(!threads && strstr(logged, "off")); settings = NULL;
    fresh(NULL); home(22000); answered("x", 0, 0, 0); home(63000); assert(threads == 1); answered(NULL, 9, 8, 7); home(100); assert(strstr(said, "9.8.7")); home(7200000); assert(!threads);
    fresh("Update check=0\n"); home(100000); assert(!threads && !said[0] && strstr(logged, "off"));
    fresh(NULL); no_thread = 1; home(100000); no_thread = 0; assert(!threads && !said[0] && strstr(logged, "no thread"));
    /* GTA VI starts before the time is up, and while it asks */
    fresh(NULL); starts = 1; home(100000); assert(!threads && !atomic_load(&g_ask.stop)); starts = 0; home(1000); assert(threads == 1);   /* a payload has just started */
    starts = 1; home(5000); assert(!atomic_load(&g_ask.stop)); starts = 0;
    fresh(NULL); home(10000); update_away(); ms += 3600000; home(CLOSED_MS - 100); assert(!threads); home(2000); assert(threads == 1);
    assert(!atomic_load(&g_ask.stop)); update_away(); assert(atomic_load(&g_ask.stop));
    answered(STOPPED, 0, 0, 0); ms += 3600000; home(CLOSED_MS - 100); assert(!threads && !said[0]); home(2000); assert(threads == 1 && !atomic_load(&g_ask.stop));
    /* the answer came just before the game: told back on the home screen */
    answered(NULL, 9, 8, 7); update_away(); ms += 3600000; home(100); assert(!threads && said[0]);
    /* the name server never answers: no second thread, whatever happens */
    fresh(NULL); home(22000); update_away(); ms += 3600000; home(3600000); assert(threads == 1 && !said[0]);
    /* no quiet moment for a minute: one line, not again for the next app, none with the check off or when the time was spent in GTA VI */
    fresh(NULL); games = 1; home(59000); assert(!logged[0]); home(3000); assert(strstr(logged, "not asked yet, no quiet moment for 60 s: open: PPSA01317")); logged[0] = 0; home(3600000); games = 0; home(3000); games = 1; home(100000); assert(!logged[0]);
    fresh(NULL); starts = 1; home(62000); assert(strstr(logged, "something always starts")); starts = 0; home(3000); assert(threads == 1);
    fresh(NULL); for (int i = 0; i < 9; i++) { games = 1; home(40000); games = 0; home(3000); } assert(!logged[0]);
    fresh("Update check=0\n"); games = 1; home(100000); assert(!logged[0]);
    fresh(NULL); games = 1; home(5000); update_away(); ms += 3600000; home(50000); assert(!logged[0]);
    /* another game: no question while it is open, and one under way ends within a moment */
    fresh(NULL); games = 1; home(100000); assert(!threads); games = 0; home(CLOSED_MS - 1100); assert(!threads); home(3000); assert(threads == 1);
    games = 1; home(200); assert(atomic_load(&g_ask.stop));
    answered(STOPPED, 0, 0, 0); home(100000); assert(!threads); games = 0; home(CLOSED_MS + 2000); assert(threads == 1);
}
int main(void) {
    versions(); answers(); lines(); requests(); sides();
    puts("versions, answers, settings, the request at every step, main's side");
    return 0;
}
