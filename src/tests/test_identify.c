/* identify.h against a stand-in for the console: on firmware 14.00 and newer the direct map is not used on a game before mdbg has
   handed out every window of every version, whatever mdbg answers; below 14.00 nothing is asked through mdbg. Also for the two test
   builds: CFLAGS=-DTEST_ROUTE=1 (or 2) tests/run.sh */
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include "game_build.h"
#include "game/01.003.001/build.h"
#define NEW_VERSION "01.003.001"
#undef GAME_VERSION
#undef GAME_CORE
#undef GAME_READY
#define game_signatures signatures_old
#include "game/01.002.001/build.h"
#undef game_signatures
#define signatures_new game_signatures
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* ---- the console */
#define VERSION "test"
#define PID 77
static int64_t T;                                             /* us */
static int64_t now_ms(void) { return T / 1000; }
static int f_usleep(unsigned us) { T += us; return 0; }
#define usleep f_usleep
static char logged[2048], told[1024];
static int notes, steps;
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); }
static void lg_step(const char *s) { steps++; lg("%s", s); }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(told, sizeof told, f, a); va_end(a); notes++; }
static char g_gta_title[16] = "PPSA38500";
static struct timeval g_gta_start = { 1000, 5 };
static uint32_t fw;
static uint32_t kernel_get_fw_version(void) { return fw; }

/* the game: its code is in from real_at on, and it closes at gone_at */
enum way { GIVES, SAYS_DONE, FAILS, ZEROS, PART, ONE_LOCKED, CHANGES };       /* what mdbg does before real_at */
static struct { enum way way; const struct game_window *shows; size_t n; int64_t real_at, gone_at, dmap_at; int odd, no_base, moves; } G;
static const uint32_t locked_rva = 0x5E2983A;                 /* ONE_LOCKED: the last window of the older version */
static int asked, direct, direct_early, late_looks;          /* late_looks: at a game that has closed */
static uint64_t g_cr3;
static int alive(void) { return now_ms() < G.gone_at; }
static pid_t find_gta(void) { return alive() ? PID : -1; }
static uint64_t load_base(void) { return G.moves ? 0x400000 : 0x23950000; }
static uint64_t eboot_base(pid_t pid) { assert(pid == PID); late_looks += !alive(); return alive() && !G.no_base ? load_base() : 0; }
static uint64_t proc_cr3(pid_t pid) { assert(pid == PID); return alive() ? 0x1000 + load_base() : 0; }
static void code(uint64_t va, uint8_t *b, size_t n) {         /* what is really there */
    memset(b, 0x90, n);
    for (size_t i = 0; i < G.n; i++) if (va == load_base() + G.shows[i].rva) memcpy(b, G.shows[i].bytes, n);
    if (G.odd && va == load_base() + G.shows[0].rva) b[3] ^= 1;
}
static int given;                                             /* mdbg has handed out every window since the game is where it is */
static int mdbg_copyout(pid_t pid, intptr_t va, void *b, size_t n) {
    uint8_t c[16];
    assert(pid == PID && n == sizeof c);
    asked++; T += 200;
    if (!alive()) return -1;
    code((uint64_t)va, c, n);
    enum way way = now_ms() >= G.real_at ? GIVES : G.way;
    int last = (uint64_t)va == load_base() + locked_rva;
    if (last) given = way == GIVES;
    if (way == SAYS_DONE || (way == ONE_LOCKED && last)) return 0;
    if (way == FAILS) return -1;
    if (way == ZEROS) memset(c, 0, n);
    if (way == CHANGES) c[5] = (uint8_t)(asked | 1);
    memcpy(b, c, way == PART ? 9 : n);
    if (G.moves && given) G.moves = given = 0;                /* with mdbg's last answer: what it said is no longer about this place */
    return 0;
}
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    assert(!wr);
    direct++;
    if (!given) direct_early++;                               /* this is what takes the console down */
    if (now_ms() < G.dmap_at) return -1;
    code(va, b, n);
    return 0;
}
#include "identify.h"

static int ready(void) { return 1; }
const struct game_core core_01003001 = { NEW_VERSION, signatures_new, COUNT(signatures_new), ready, NULL };
const struct game_core core_01002001 = { GAME_VERSION, signatures_old, COUNT(signatures_old), ready, NULL };

static int64_t took;
static const struct game_core *starts(enum way way, int64_t real_after) {     /* a launch of the new version; the rest of G is set by the caller */
    int64_t t = now_ms();
    uint64_t base;
    G.way = way; G.real_at = real_after < 0 ? INT64_MAX : t + real_after;
    asked = direct = direct_early = late_looks = notes = steps = given = 0; logged[0] = told[0] = 0;
    const struct game_core *c = identify_game(PID, &base);
    took = now_ms() - t;
    if (c) assert(base == load_base() && g_cr3 == proc_cr3(PID));
    return c;
}
static void game(const struct game_window *w, size_t n) {
    memset(&G, 0, sizeof G);
    G.shows = w; G.n = n; G.gone_at = INT64_MAX;
    g_gta_start.tv_sec++;
}
#define NEW_GAME() game(signatures_new, COUNT(signatures_new))
static int refused(int locked) { return notes == 1 && strstr(told, locked ? "PS Store" : "could not read the code") && strstr(logged, "left alone") && !direct; }

static void asks_first(void) {
    static const enum way NEVER[] = { SAYS_DONE, FAILS, PART, ONE_LOCKED };
    const struct { const struct game_core *core; const struct game_window *w; size_t n; } V[] = {
        { &core_01003001, signatures_new, COUNT(signatures_new) }, { &core_01002001, signatures_old, COUNT(signatures_old) } };
    for (int v = 0; v < 2; v++) {
        /* a copy that is handed out: known at the first look, and only then the direct map */
        game(V[v].w, V[v].n);
        assert(starts(GIVES, 0) == V[v].core && direct && !direct_early && !notes && steps == 1 && took < 20);
        assert(strstr(logged, "asked through mdbg 1 time,"));
        /* never handed out, whatever that looks like: said once, the direct map never used */
        for (size_t i = 0; i < COUNT(NEVER); i++) {
            game(V[v].w, V[v].n);
            assert(!starts(NEVER[i], -1) && refused(NEVER[i] != FAILS) && took >= ASK_MS && took < ASK_MS + 200);
            /* the list of processes misses it for a moment, and it is found again: not asked again, not said again */
            assert(!starts(NEVER[i], -1) && !asked && !direct && !notes);
            /* the next start is looked at anew, also with the same pid */
            game(V[v].w, V[v].n);
            assert(starts(GIVES, 0) == V[v].core && asked);
        }
        /* slow, in every way: known as soon as the code is in, no message */
        for (enum way w = SAYS_DONE; w <= CHANGES; w++)
            for (int64_t ms = 1; ms < ASK_MS - 200; ms = ms * 3 + 7) {
                game(V[v].w, V[v].n);
                assert(starts(w, ms) == V[v].core && !direct_early && !notes && took >= ms - 1 && took < ms + (ms < ASK_FAST_MS ? 30 : 130));
            }
    }
    NEW_GAME();                                                /* below 14.00 a game has 20 s and more to be readable: here too */
    assert(starts(SAYS_DONE, 25000) == &core_01003001 && !direct_early && !notes);
    /* never filled in, or never the same twice: nobody knows why, so not called a PS Store copy */
    for (int w = 0; w < 2; w++) {
        NEW_GAME();
        assert(!starts(w ? CHANGES : ZEROS, -1) && !direct && notes == 1 && strstr(told, "could not read the code"));
    }
    NEW_GAME(); G.no_base = 1;
    assert(!starts(GIVES, 0) && !asked && !direct && notes == 1 && strstr(told, "could not read the code"));
    /* real bytes of no version: said at once, without the direct map */
    NEW_GAME(); G.odd = 1;
    assert(!starts(GIVES, 0) && !direct && notes == 1 && strstr(told, "does not know") && took < 20);
    /* the same with a window that is not handed out: not taken for another version */
    NEW_GAME(); G.odd = 1;
    assert(!starts(ONE_LOCKED, -1) && refused(1));
    /* handed out, but the page tables take longer: waits as below 14.00 */
    NEW_GAME(); G.dmap_at = now_ms() + 700;
    assert(starts(GIVES, 0) == &core_01003001 && took >= 699 && took < 720 && !notes);
    /* it moved between mdbg's answer and the first use of the direct map: asked again */
    NEW_GAME(); G.moves = 1;
    assert(starts(GIVES, 0) == &core_01003001 && asked == 24 && !direct_early && !notes);
    /* closed while it was asked: nothing said, and not remembered */
    for (int64_t ms = 1; ms < ASK_MS; ms += ms < ASK_FAST_MS ? 97 : 733)
        for (int w = 0; w < 2; w++) {
            NEW_GAME(); G.gone_at = now_ms() + ms;
            assert(!starts(w ? FAILS : SAYS_DONE, -1) && !direct && !notes);
            if (ms > ASK_FAST_MS + 200) assert(!late_looks && took <= ms + 101);      /* looked for before every look */
            else assert(late_looks <= 20 && took <= ms + 210);
        }
}
static void as_before(void) {                                  /* below 14.00: 3.0.0's way */
    NEW_GAME();
    assert(starts(SAYS_DONE, -1) == &core_01003001 && !asked && !steps && !notes);
    assert(!strcmp(logged, "GTA VI PPSA38500 01.003.001 pid 77 base 0x23950000 (title ID accepted: its code matches)"));
    NEW_GAME(); G.dmap_at = INT64_MAX;
    assert(!starts(SAYS_DONE, -1) && !asked && took == 4000 * 5 && notes == 1 && strstr(told, "could not read the code"));
    NEW_GAME(); G.odd = 1;
    assert(!starts(SAYS_DONE, -1) && !asked && took == 0 && notes == 1 && strstr(told, "does not know"));
}

int main(void) {
    static const uint32_t BELOW[] = { 0x13000000, 0x13600007, 0x13990000 }, FROM_14[] = { 0x14000000, 0x14230000, 0x14420001, 0x15000000, 0 };
    T = 5000000;
#if TEST_ROUTE == 2
    for (fw = 0x13000000; fw <= 0x14000000; fw += 0x1000000) {
        NEW_GAME();
        assert(!starts(GIVES, 0) && asked && refused(1));
    }
    puts("test build TEST=locked: every game refused, the direct map never used");
    return 0;
#endif
    for (size_t i = 0; i < COUNT(BELOW); i++) { fw = BELOW[i]; TEST_ROUTE ? asks_first() : as_before(); }
    for (size_t i = 0; i < COUNT(FROM_14); i++) { fw = FROM_14[i]; asks_first(); }
    puts(TEST_ROUTE ? "test build TEST=route: mdbg first on any firmware" : "mdbg first from 14.00 on, 3.0.0's way below");
    return 0;
}
