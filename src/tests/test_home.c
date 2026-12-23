/* with: ../third_party/bearssl */
/* The home screen as main.c's wait_game runs it: the radio player (player.c) and the update check (update_check.c) in one loop, on
   the console of test_player.c. No player is ever loaded while the question is under way, no question is begun within 5 s after a
   load, of the player or of any payload, nor while an app is open, and both still happen. The thread that asks is only a duration here. */
#define HOME_STEP()      home_step()
#define GAME_STARTS()    update_away()
#define LEONIDA_LOADED() question_new()
static int home_step(void);
static void question_new(void);
void update_away(void);
#define main player_main
#include "test_player.c"
#undef main
#include <pthread.h>

static struct { int on, asks; int64_t from, to, name, all, loaded, last, app; int open; } q;   /* app: when another one was last open, open: turns of the loop so far;
    name: so long the name server takes, all: the whole question */
static int f_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *x) {
    (void)a; (void)f; (void)x; *t = pthread_self();
    assert(!q.on && !alive(gta.from, gta.to) && !alive(other.from, other.to));
    assert(T - q.loaded >= 5000 && T - q.app >= 19000);
    assert(!(alive(misc.from, misc.to) && T - misc.from < 5000) && !(alive(host.from, host.to) && T - host.from < 30000));
    q.on = 1; q.asks++; q.from = q.last = T; q.to = T + q.all;
    return 0;
}
static int f_join(pthread_t t, void **r) { (void)t; (void)r; assert(!q.on); return 0; }
#define pthread_create f_create
#define pthread_join f_join
#include "../update_check.c"
int sceNetPoolCreate(const char *n, int s, int f) { (void)n; (void)s; (void)f; return -1; }
int sceNetPoolDestroy(int p) { return p; }
int sceNetResolverCreate(const char *n, int p, int f) { (void)n; (void)p; (void)f; return -1; }
int sceNetResolverDestroy(int r) { return r; }
int sceNetResolverStartNtoa(int r, const char *h, in_addr_t *a, int t, int n, int f) { (void)r; (void)h; (void)a; (void)t; (void)n; (void)f; return -1; }

static void question_new(void) {                             /* Leonida is loaded: the old one's thread is gone with it */
    memset(&g_up, 0, sizeof g_up); g_up.away = 1; memset(&g_ask, 0, sizeof g_ask);
    q.on = q.asks = 0; q.loaded = q.app = -1000000;
}
static void question_runs(void) {
    if (!q.on) return;
    int stop = atomic_load(&g_ask.stop);                     /* seen within 50 ms, but not while the name server is asked */
    int64_t end = !stop ? q.to : T + 50 > q.from + q.name ? T : q.from + q.name;
    if (T < end) return;
    q.on = 0; g_ask.why = stop ? STOPPED : q.asks % 4 ? NULL : "no answer in time"; g_ask.newest = (struct version){ { 1, 0, 0 }, 0 };
    atomic_store(&g_ask.ended, 1);
}
static int home_step(void) {                                 /* one turn of wait_game */
    question_runs();
    q.open = alive(other.from, other.to) ? q.open + 1 : 0;
    if (q.open > 50) q.app = T;                              /* it looks once a second */
    int l = loads, settled = player_home(update_asking());
    if (loads > l) { assert(!q.on || T - q.from >= 30000); q.loaded = T; }
    update_home(!settled);
    return settled;
}
int main(void) {
    snprintf(g_cfg_path, sizeof g_cfg_path, "/tmp/test_home.%d", (int)getpid());
    static const int64_t LONG[] = { 500, 6000, 21000 };
    int runs = 0; int64_t late_load = 0, late_ask = 0;
    for (int i = 0; i < 3; i++) for (int64_t yt = 0; yt <= 40000; yt += 250) for (int game_first = 0; game_first < 2; game_first++) {
        fresh(); q.name = LONG[i] / 2; q.all = LONG[i]; host.from = T - yt; host.to = INT64_MAX;   /* YouTube was opened yt before Leonida came */
        if (game_first) { home(yt); game(60000, 1); }        /* and a start of GTA VI at any moment of it */
        int64_t t0 = T; home(100000); runs++;
        assert(loads == 1 && pl.kind == OURS && told && q.asks >= 1 && !q.on);
        if (!game_first && q.loaded - t0 > late_load) late_load = q.loaded - t0;
        if (!game_first && q.last - t0 > late_ask) late_ask = q.last - t0;
    }
    fresh(); SAY("a name server that never answers does not keep the player away"); q.name = q.all = 1LL << 40; setting = 0; home(30000); assert(q.on);
    setting = 1; home(60000); assert(loads == 1);
    printf("%d starts, never both at once, player after %lld ms at most, question after %lld ms. ", runs, (long long)late_load, (long long)late_ask);
    q.name = 3000; q.all = 9000; random_days(3000);
    remove(g_cfg_path);
    return 0;
}
