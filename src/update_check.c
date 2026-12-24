/* Leonida Enhanced Edition: is a newer version out? Once per start of Leonida, on the home screen, GitHub is asked for the address
   of the newest release. This is the only thing Leonida asks the network, and it downloads and installs nothing.

   github.com answers /releases/latest with a redirect to /releases/tag/v<version>. That one line is all that is read, and only a
   version number that looks exactly as ours do is ever shown. Releases marked as test builds are never "latest" there.

   The secure connection is BearSSL's (third_party/bearssl), over plain sockets, and not the console's own libraries: those would have
   to be loaded, and the SDK's loader uses the same unlocked access to the kernel as the rest of Leonida does at a start of the game.

   Three parts: what is pure text, the request (a thread of its own, which touches nothing but its socket and g_ask), and the side of
   main.c, which decides, writes the log and never waits. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "bearssl.h"
#include "leonida.h"
#include "quiet.h"
#include "update_check.h"
#include "update_ca.h"

#define HOST     "github.com"
#define REPO     "/lowbit/leonida-enhanced-edition/releases/"
#define REQUEST  "GET " REPO "latest HTTP/1.1\r\nHost: " HOST "\r\nUser-Agent: leonida-ee\r\nConnection: close\r\n\r\n"
#define SETTING  "Update check"
#ifndef ASK_MS                          /* the tests have shorter ones */
#define LOOK_MS  1000                   /* how often it looks what the console is doing, and while it asks */
#define LOOK_ASK_MS 100
#define ASK_MS   15000                  /* the whole request, but for the name server */
#define NAME_US  3000000                /* the name server, per try */
#define PAUSE_MS 60000                  /* the first pause after a question nobody answered. Each next one is twice as long, */
#define TELL_MS  60000                  /* so long without a quiet moment: the log says it */
#define PAUSES   6                      /* so often: 64 minutes at most */
#define SLICE_MS 50                     /* the longest wait before the next look at g_ask.stop */
#endif

/* ------------------------------------------------------------ text */
struct version { int n[3], test; };     /* test: 3.0.0-test6, which is older than 3.0.0 */

/* "3.0.0" and nothing else in len bytes; own: "-something" may follow. 1 = it is one */
static int version_read(const char *s, size_t len, int own, struct version *v) {
    size_t i = 0;
    memset(v, 0, sizeof *v);
    for (int k = 0; k < 3; k++) {
        if (k && (i == len || s[i++] != '.')) return 0;
        size_t from = i;
        while (i < len && s[i] >= '0' && s[i] <= '9' && i - from < 3) v->n[k] = v->n[k] * 10 + (s[i++] - '0');
        if (i == from || (i - from > 1 && s[from] == '0')) return 0;
    }
    v->test = own && i + 1 < len && s[i] == '-';
    return i == len || v->test;
}
static int version_newer(const struct version *a, const struct version *b) {
    for (int k = 0; k < 3; k++) if (a->n[k] != b->n[k]) return a->n[k] > b->n[k];
    return !a->test && b->test;
}
static const char NO_END[] = "the answer has no end";
/* The head of the answer (up to its empty line): the version its one Location line names. NULL = found, NO_END = there must be more
   to come, else why not */
static const char *answer_read(const char *s, size_t len, int *status, struct version *v) {
    static const char TAG[] = "https://" HOST REPO "tag/v";
    const char *end = s + len, *p, *found = NULL; size_t n = 0;
    *status = 0;
    if (len < 13) return NO_END;
    if (memcmp(s, "HTTP/1.", 7) || s[8] != ' ' || s[12] != ' ') return "no HTTP answer";
    for (int i = 9; i < 12; i++) {
        if (s[i] < '0' || s[i] > '9') return "no HTTP answer";
        *status = *status * 10 + (s[i] - '0');
    }
    if (*status != 302 && *status != 301) return "not the answer it should be";
    for (p = s; p < end; p++) {
        const char *line = p;
        if (!(p = memchr(p, '\n', (size_t)(end - p)))) break;
        size_t k = (size_t)(p - line);
        if (k && line[k - 1] == '\r') k--;
        if (!k) return !found ? "no address in the answer" : n > sizeof TAG - 1 && !memcmp(found, TAG, sizeof TAG - 1) &&
                       version_read(found + sizeof TAG - 1, n - (sizeof TAG - 1), 0, v) ? NULL : "the address names no version";
        if (k < 9 || strncasecmp(line, "location:", 9)) continue;
        if (found) return "two addresses in the answer";
        for (found = line + 9, n = k - 9; n && (*found == ' ' || *found == '\t'); n--) found++;
    }
    return NO_END;
}
/* a line of settings.txt, read as vipatch.c's cfg_line does: 1 on, 0 off, -1 = another setting */
static int setting_read(const char *b) {
    const char *eq = strchr(b, '='), *e = eq;
    if (!eq) return -1;
    while (*b == ' ' || *b == '\t') b++;
    while (e > b && (e[-1] == ' ' || e[-1] == '\t')) e--;
    return (size_t)(e - b) == sizeof SETTING - 1 && !strncasecmp(b, SETTING, sizeof SETTING - 1) ? atoi(eq + 1) != 0 : -1;
}

/* ------------------------------------------------------------ the request, on its own thread. It writes no log: lg belongs to main */
int sceNetPoolCreate(const char *name, int size, int flags);
int sceNetPoolDestroy(int pool);
int sceNetResolverCreate(const char *name, int pool, int flags);
int sceNetResolverDestroy(int resolver);
int sceNetResolverStartNtoa(int resolver, const char *host, in_addr_t *addr, int timeout_us, int retries, int flags);

static struct {
    atomic_int stop, ended;             /* main: give up. The thread: the rest is filled in */
    const char *why;                    /* no answer: what went wrong, NULL = there is one */
    int code;                           /* BearSSL's error or the HTTP status, 0 = the network failed before there was one */
    struct version newest;
} g_ask;
static const char STOPPED[] = "a game started";

static const char *name_look_up(in_addr_t *addr) {   /* the console's own name server, whatever the player set */
    int pool = sceNetPoolCreate("leonida", 0x4000, 0), res = pool < 0 ? -1 : sceNetResolverCreate("leonida", pool, 0);
    int r = res < 0 ? -1 : sceNetResolverStartNtoa(res, HOST, addr, NAME_US, 1, 0);
    if (res >= 0) sceNetResolverDestroy(res);
    if (pool >= 0) sceNetPoolDestroy(pool);
    return r < 0 ? "the name " HOST " was not found" : NULL;
}
/* Waits until the socket is ready for one of the events. NULL = it is */
static const char *wait_for(int s, short events, int64_t until) {
    struct pollfd p = { .fd = s, .events = events };
    for (;;) {
        if (atomic_load(&g_ask.stop)) return STOPPED;
        if (now_ms() >= until) return "no answer in time";
        int r = poll(&p, 1, SLICE_MS);
        if (r > 0) return NULL;
        if (r < 0 && errno != EINTR) return "the connection failed";
    }
}
static const char *dial(int s, in_addr_t addr, int64_t until) {
    struct sockaddr_in a; int err = 0; socklen_t n = sizeof err;
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(443); a.sin_addr.s_addr = addr;
    int fl = fcntl(s, F_GETFL, 0);
    if (fl < 0 || fcntl(s, F_SETFL, fl | O_NONBLOCK) < 0) return "no socket";
    if (!connect(s, (struct sockaddr *)&a, sizeof a)) return NULL;
    if (errno != EINPROGRESS) return HOST " is not reachable";
    const char *why = wait_for(s, POLLOUT, until);
    if (why) return why;
    return getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &n) || err ? HOST " is not reachable" : NULL;
}
/* TLS 1.2 with the certificate checked for HOST against the roots of update_ca.h */
static void tls_begin(br_ssl_client_context *c, br_x509_minimal_context *x) {
    static const uint16_t SUITES[] = {
        BR_TLS_ECDHE_ECDSA_WITH_AES_128_GCM_SHA256, BR_TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256,
        BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256, BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256,
        BR_TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384, BR_TLS_ECDHE_RSA_WITH_AES_256_GCM_SHA384 };
    static const struct { int id; const br_hash_class *c; } HASH[] = {
        { br_sha256_ID, &br_sha256_vtable }, { br_sha384_ID, &br_sha384_vtable }, { br_sha512_ID, &br_sha512_vtable } };
    unsigned char seed[32];
    br_ssl_client_zero(c);
    br_ssl_engine_set_versions(&c->eng, BR_TLS12, BR_TLS12);
    br_ssl_engine_set_suites(&c->eng, SUITES, sizeof SUITES / sizeof SUITES[0]);
    br_x509_minimal_init(x, &br_sha256_vtable, TAs, TAs_NUM);
    for (size_t i = 0; i < sizeof HASH / sizeof HASH[0]; i++) {
        br_ssl_engine_set_hash(&c->eng, HASH[i].id, HASH[i].c);
        br_x509_minimal_set_hash(x, HASH[i].id, HASH[i].c);
    }
    br_ssl_engine_set_ec(&c->eng, &br_ec_all_m31);
    br_ssl_engine_set_ecdsa(&c->eng, br_ecdsa_i31_vrfy_asn1);
    br_ssl_engine_set_rsavrfy(&c->eng, br_rsa_i31_pkcs1_vrfy);
    br_x509_minimal_set_ecdsa(x, &br_ec_all_m31, br_ecdsa_i31_vrfy_asn1);
    br_x509_minimal_set_rsa(x, br_rsa_i31_pkcs1_vrfy);
    br_ssl_engine_set_x509(&c->eng, &x->vtable);
    br_ssl_engine_set_prf_sha256(&c->eng, &br_tls12_sha256_prf);
    br_ssl_engine_set_prf_sha384(&c->eng, &br_tls12_sha384_prf);
    br_ssl_engine_set_aes_ctr(&c->eng, &br_aes_ct64_ctr_vtable);
    br_ssl_engine_set_ghash(&c->eng, &br_ghash_ctmul64);
    br_ssl_engine_set_gcm(&c->eng, &br_sslrec_in_gcm_vtable, &br_sslrec_out_gcm_vtable);
    br_ssl_engine_set_chacha20(&c->eng, &br_chacha20_ct_run);
    br_ssl_engine_set_poly1305(&c->eng, &br_poly1305_ctmul_run);
    br_ssl_engine_set_chapol(&c->eng, &br_sslrec_in_chapol_vtable, &br_sslrec_out_chapol_vtable);
    arc4random_buf(seed, sizeof seed);
    br_ssl_engine_inject_entropy(&c->eng, seed, sizeof seed);
}
/* Sends REQUEST and reads the head of the answer. Every wait is wait_for's. */
static const char *talk(int s, int64_t until) {
    static br_ssl_client_context c; static br_x509_minimal_context x; static unsigned char io[BR_SSL_BUFSIZE_MONO];
    static char head[16384];
    size_t have = 0, n; int sent = 0;
    tls_begin(&c, &x);
    br_ssl_engine_set_buffer(&c.eng, io, sizeof io, 0);
    if (!br_ssl_client_reset(&c, HOST, 0)) return "the secure connection could not be set up";
    for (;;) {
        unsigned st = br_ssl_engine_current_state(&c.eng); unsigned char *b;
        if (st == BR_SSL_CLOSED) {
            g_ask.code = br_ssl_engine_last_error(&c.eng);
            return g_ask.code == BR_ERR_X509_EXPIRED ? "the certificate is not valid today, or the console's clock is wrong" :
                   g_ask.code > BR_ERR_X509_OK && g_ask.code < BR_ERR_RECV_FATAL_ALERT ? "the certificate was refused" : "the secure connection failed";
        }
        if (st & BR_SSL_RECVAPP) {
            b = br_ssl_engine_recvapp_buf(&c.eng, &n);
            if (n > sizeof head - have) n = sizeof head - have;
            memcpy(head + have, b, n); have += n;
            br_ssl_engine_recvapp_ack(&c.eng, n);
            const char *why = answer_read(head, have, &g_ask.code, &g_ask.newest);
            if (why != NO_END || have == sizeof head) return why;
            g_ask.code = 0;             /* what comes next can still fail */
            continue;
        }
        if (st & BR_SSL_SENDAPP && !sent) {
            b = br_ssl_engine_sendapp_buf(&c.eng, &n);
            if (n < sizeof REQUEST - 1) return "the secure connection failed";
            memcpy(b, REQUEST, sizeof REQUEST - 1);
            br_ssl_engine_sendapp_ack(&c.eng, sizeof REQUEST - 1);
            br_ssl_engine_flush(&c.eng, 0);
            sent = 1;
            continue;
        }
        int out = (st & BR_SSL_SENDREC) != 0;
        const char *why = wait_for(s, out ? POLLOUT : POLLIN, until);
        if (why) return why;
        b = out ? br_ssl_engine_sendrec_buf(&c.eng, &n) : br_ssl_engine_recvrec_buf(&c.eng, &n);
        ssize_t k = out ? send(s, b, n, MSG_NOSIGNAL) : recv(s, b, n, 0);
        if (k < 0 && (errno == EAGAIN || errno == EINTR)) continue;
        if (k <= 0) return "the connection was closed";
        if (out) br_ssl_engine_sendrec_ack(&c.eng, (size_t)k);
        else br_ssl_engine_recvrec_ack(&c.eng, (size_t)k);
    }
}
static void *ask(void *arg) {
    in_addr_t addr = 0;
    const char *why = name_look_up(&addr);
    if (atomic_load(&g_ask.stop)) why = STOPPED;
    if (!why) {
        int s = socket(AF_INET, SOCK_STREAM, 0); int64_t until = now_ms() + ASK_MS;
        why = s < 0 ? "no socket" : dial(s, addr, until);
        if (!why) why = talk(s, until);
        if (s >= 0) close(s);
    }
    g_ask.why = why;
    atomic_store(&g_ask.ended, 1);
    return arg;
}

/* ------------------------------------------------------------ main's side */
static struct {
    enum { HOME, ASKING, OVER } step;
    int away;                           /* a game ran since the last call */
    int failed;                         /* questions nobody answered, one after the other */
    int64_t since;                      /* ASKING: when it began */
    int64_t next, free_at;              /* the next look at the console; no question before this */
    int64_t busy; int told;             /* HOME: since when an app is open or something always starts, 0 = it is quiet; the log has it */
    pthread_t thread;
} g_up = { .away = 1 };                 /* the start of Leonida counts like the end of a game */

static int wanted(void) {               /* as settings.txt has it now; without a file or a line it is on */
    char b[256]; int on = 1, v;
    FILE *f = fopen(CFG, "r");
    if (!f) return on;
    while (fgets(b, sizeof b, f)) if ((v = setting_read(b)) >= 0) on = v;
    fclose(f);
    return on;
}
static void begin(void) {
    pthread_attr_t at;
    g_up.step = OVER;
    if (!wanted()) { lg(SETTING ": off"); return; }
    atomic_store(&g_ask.stop, 0); atomic_store(&g_ask.ended, 0); g_ask.why = NULL; g_ask.code = 0;
    if (pthread_attr_init(&at)) return;
    int r = pthread_attr_setstacksize(&at, 256 * 1024);
    if (!r) r = pthread_create(&g_up.thread, &at, ask, NULL);
    pthread_attr_destroy(&at);
    if (r) { lg(SETTING ": not done, no thread (error %d)", r); return; }
    lg(SETTING ": asking " HOST " for the newest version");
    g_up.step = ASKING; g_up.since = now_ms();
}
static void end(void) {
    const struct version *v = &g_ask.newest; struct version own;
    pthread_join(g_up.thread, NULL);     /* it has nothing left to do */
    g_up.step = OVER;
    if (g_ask.why == STOPPED) {
        lg(SETTING ": given up, a game started. Asked again on the home screen");
        g_up.step = HOME;
    } else if (g_ask.why && !g_ask.code) {      /* no network, or not yet: right after the start or a wake */
        int64_t pause = (int64_t)PAUSE_MS << (g_up.failed < PAUSES ? g_up.failed++ : PAUSES);
        lg(SETTING ": without result, %s. Asked again on the home screen in %d min", g_ask.why, (int)(pause / 60000));
        g_up.free_at = now_ms() + pause;
        g_up.step = HOME;
    } else if (g_ask.why) lg(SETTING ": without result, %s (%d)", g_ask.why, g_ask.code);
    else {
        int newer = version_read(VERSION, sizeof VERSION - 1, 1, &own) && version_newer(v, &own);
        lg(SETTING ": the newest version is %d.%d.%d, this is " VERSION "%s", v->n[0], v->n[1], v->n[2], newer ? "" : ": nothing to do");
        if (newer) notify("version %d.%d.%d is out, you have " VERSION ". Get it on GitHub.", v->n[0], v->n[1], v->n[2]);
    }
}
void update_away(void) {
    atomic_store(&g_ask.stop, 1);
    g_up.away = 1;
}
static void not_before(int64_t t) { if (g_up.free_at < t) g_up.free_at = t; }
/* A name server that never answers does not count for ever: its thread does nothing by then, and the radio player must not wait for it */
int update_asking(void) { return g_up.step == ASKING && now_ms() - g_up.since < 2 * ASK_MS; }
void update_home(int wait) {
    int64_t t = now_ms();
    if (g_up.step == OVER) return;
    if (g_up.step == ASKING && atomic_load(&g_ask.ended)) end();
    if (g_up.away) { g_up.away = 0; g_up.busy = 0; not_before(t + CLOSED_MS); }
    if (wait) not_before(t + QUIET_MS);
    if (t < g_up.next) return;
    g_up.next = t + (g_up.step == ASKING ? LOOK_ASK_MS : LOOK_MS);
    struct look l; int is = console_look(&l);
    if (is == QUIET || g_up.step == ASKING) g_up.busy = 0;
    else if (!g_up.busy) g_up.busy = t;
    else if (!g_up.told && t - g_up.busy >= TELL_MS && wanted()) {
        g_up.told = 1;
        lg(SETTING ": not asked yet, no quiet moment for %d s: %s%s", TELL_MS / 1000, is == APP_OPEN ? "open: " : "something always starts", is == APP_OPEN ? l.app : "");
    }
    if (is == APP_OPEN) { atomic_store(&g_ask.stop, 1); not_before(t + CLOSED_MS); }
    else if (g_up.step == HOME && is == QUIET && t >= g_up.free_at) begin();     /* not next to the start of another payload either */
}
