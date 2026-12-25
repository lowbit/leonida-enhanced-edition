/* The log's checks on a simulated game: the look before the first write (look.h), the CHECK lines, frame rate, criminal profile
   score and safe start (safe_start.h). */
#define _GNU_SOURCE
#include <assert.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#include "this_build.h"

#define DIR_ "."
#define VERSION "test"
#define BASE 0x400000ull
#define OWN_RVA 0xE800000u
#define IMAGE 0xE840000u
#define HEAP 0x20000000ull
#define HEAP_SIZE 0x100000u
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static uint8_t *image, heap[HEAP_SIZE];
static uint64_t g_base = BASE, g_cr3 = 1;
static int g_on[48], g_cfg[48], g_own = 1, g_own_pending, g_40_wait, read_ms, notes, g_found_running, unread;
static const char *g_hz_off, *g_uc_off;
static int rate = -1, at120;                                    /* frame_rate.h: the group chosen, 120 Hz on */
static int rate_chosen(void) { return rate; }
static int hz_on(void) { return at120; }
static int64_t clock_ms = 1000000, age_ms = 1000, runs_ms;
static int gone, gone_in, dead_reads;                          /* the game closes after gone_in reads */
static char logged[1 << 20], last_note[512];
static const char g_build[] = "test build";
enum { END_CLOSED, END_CRASHED, END_UNKNOWN };
static void lg(const char *f, ...) {
    size_t k = strlen(logged);
    va_list a; va_start(a, f); int n = vsnprintf(logged + k, sizeof logged - k - 2, f, a); va_end(a);
    assert(n > 0 && n < 1024);
    strcat(logged, "\n");
}
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); notes++; }
static int64_t now_ms(void) { return clock_ms; }
static int64_t gta_age_ms(void) { return age_ms; }
static uint32_t joaat_l(const char *s) { return (uint32_t)strlen(s); }
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
#include "tab_base.h"
static uint8_t *place(uint64_t va, size_t n) {
    if (va >= BASE && va + n <= BASE + IMAGE) return image + (va - BASE);
    if (va >= HEAP && va + n <= HEAP + HEAP_SIZE) return heap + (va - HEAP);
    return NULL;
}
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    uint8_t *p = place(va, n);
    assert(!wr);                                               /* everything here only reads the game */
    clock_ms += read_ms;
    if (gone) dead_reads++;
    if (gone_in && !--gone_in) gone = 1;
    if (!p || unread) return -1;
    memcpy(b, p, n);
    return 0;
}
static int uc_wanted(void);
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int group_state(uint64_t base, const struct pgroup *g) { (void)base; (void)g; return S_ORIG; }
static int track_moved_on(const struct pline *l, const uint8_t *c) { (void)l; (void)c; return 0; }
static uint64_t proc_cr3(pid_t pid) { (void)pid; return gone ? 0 : g_cr3; }
static pid_t g_pid = 1;
static int own_gone(pid_t pid) { (void)pid; return 0; }
static int stopped, stops;
static int fake_usleep(unsigned us) { clock_ms += us / 1000; if (!stopped) runs_ms += us / 1000; return 0; }
#define usleep fake_usleep
static int fake_kill(pid_t pid, int sig) { (void)pid; stopped = sig == SIGSTOP; stops += stopped; return 0; }
#define kill fake_kill
static int sync_fails;
static int fake_fsync(int fd) { (void)fd; return -sync_fails; }
#define fsync fake_fsync
#include "live_code.h"
#if HAS_RADIO
#include "names_site.h"
#endif
#include "cave_guard.h"
#include "log_check.h"
#include "look.h"
#include "safe_start.h"
#pragma GCC diagnostic pop

static int uc_wanted(void) { return is_on("Uncensored"); }
static void line_put(const struct pline *l, int on) { hexb(on ? l->new_ : l->orig, image + l->rva, (int)l->n); }
static void put(int i, int on) { g_on[i] = g_cfg[i] = on; for (int k = 0; k < GROUPS[i].n; k++) line_put(&GROUPS[i].l[k], on); }
static void fresh(void) {
    memset(image, 0, IMAGE); memset(g_on, 0, sizeof g_on); logged[0] = 0; notes = 0;
    for (int i = 0; i < NMORE; i++) for (int k = 0; k < LOOK_MORE[i].n; k++) line_put(&LOOK_MORE[i].l[k], 0);
    for (int i = 0; i < N_GROUPS; i++) put(i, 0);
}
static void check_all(void) { check_start(); while (g_ck.part) check_step(); }
static int idx(const char *name) { int i = cfg_index(name); if (i < 0) abort(); return i; }
static void word(uint32_t rva, uint64_t v, size_t n) { memcpy(image + rva, &v, n); }
static int has(const char *s) { return strstr(logged, s) != NULL; }
#undef assert
#define assert(x) ((x) ? (void)0 : (fprintf(stderr, "%d: %s\n%.3000s\n", __LINE__, #x, logged), abort()))

int main(void) {
    char dir[] = "/tmp/look-XXXXXX";
    assert((image = calloc(1, IMAGE)) && mkdtemp(dir) && !chdir(dir));

    /* the look: groups with a site of their own in the game's code */
    int own[48], n = 0;
    uint32_t at[48];
    for (int i = 0; i < N_GROUPS; i++) for (int k = 0; k < GROUPS[i].n && IS_HERE(GROUPS[i].l); k++) {
        const struct pline *l = &GROUPS[i].l[k];
        int shared = l->rva >= OWN_RVA || line_is_cave(l);
        for (int j = 0; j < N_GROUPS; j++) for (int m = 0; m < GROUPS[j].n; m++) shared |= j != i && GROUPS[j].l[m].rva == l->rva;
        if (!shared) { own[n] = i; at[n++] = l->rva; break; }
    }
    fresh(); assert(!look_all(1, BASE, 0) && has("0 option(s) do not fit") && !has("NOTHING"));
    if (n > 3) {
        for (int odd = 1; odd <= 3; odd++) {                   /* two may differ, three are too many */
            fresh();
            for (int i = 0; i < odd; i++) image[at[i]] ^= 0x5A;
            int64_t t = clock_ms;                              /* another mod's one or two must not make 120 Hz late */
            assert(look_all(1, BASE, 0) == (odd > LOOK_ODD ? -1 : 0) && has("is not the game's code") && has("NOTHING") == (odd > LOOK_ODD));
            assert(odd > LOOK_ODD ? clock_ms - t >= LOOK_WAIT_MS : clock_ms - t < 500);
        }
        fresh(); put(own[0], 1); put(own[1], 1); put(own[2], 1); put(own[3], 1);   /* our own bytes of an earlier run fit */
        assert(!look_all(1, BASE, 0) && has("0 option(s) do not fit"));
    }
    if (IS_HERE(gW21) && IS_HERE(gV)) {                        /* one place three options share counts once */
        fresh(); image[UW_SITE + 1] ^= 0x5A;
        assert(!look_all(1, BASE, 0) && has("; 1 option(s) do not fit"));
        fresh(); image[UW_CAVE + 3] = 0xCC;                    /* another mod in a free place is not another game */
        assert(!look_all(1, BASE, 0) && has("is not free") && has("0 option(s) do not fit"));
    }
#ifdef OLDER_SITE
    static const uint8_t older[8] = { 0xE9, 0x3B, 0x05, 0x00, 0x07, 0x90, 0x90, 0x90 };   /* v1.2.0's patches.h */
    fresh(); memcpy(image + OLDER_SITE, older, 8); assert(look_all(1, BASE, 0) == LOOK_OLDER && has("1.2.0"));
#endif
    fresh(); unread = 1; assert(look_all(1, BASE, 0) == -1 && has("not readable") && !stops); unread = 0;
    fresh(); stopped = 1; runs_ms = 0; assert(!look_all(1, BASE, 1) && stopped && !runs_ms);   /* the game held for Uncensored: it does not run on */
    /* but in the waits, or its code would never come: long ones while much is missing, short ones for another mod's one or two places */
    unread = 1; stops = 0; assert(look_all(1, BASE, 1) == -1 && stopped && runs_ms > 2000 && stops <= LOOK_WAIT_MS / 20); unread = 0;
    fresh(); image[gMB[0].rva] ^= 0x5A; runs_ms = stops = 0;
    assert(!look_all(1, BASE, 1) && stopped && stops >= LOOK_FEW_MS / 5 && runs_ms <= LOOK_FEW_MS + 5); stopped = 0;
    /* the place of Uncensored counts only with the row on */
    int uc = idx("Uncensored");
    fresh(); image[gUC[0].rva] ^= 0x5A; assert(!look_all(1, BASE, 0) && has("; 0 option(s) do not fit"));
    logged[0] = 0; g_on[uc] = 1; assert(!look_all(1, BASE, 0) && has("; 1 option(s) do not fit"));

    /* CHECK, for every option there is */
    for (int i = 0; i < N_GROUPS; i++) {
        if (!GROUPS[i].n || !supported_setting(&GROUPS[i])) continue;
        char want[128];
        fresh(); look_new_game(); put(i, 1); check_all();
        snprintf(want, sizeof want, "CHECK %s: wanted on, %d/%d ours, ok", GROUPS[i].name, GROUPS[i].n, GROUPS[i].n);
        if (!has(want) || has("WRONG:") || !has(" 0 of them WRONG")) { fputs(logged, stderr); return 1; }
        const struct pline *l = &GROUPS[i].l[GROUPS[i].n - 1];
        logged[0] = 0; line_put(l, 0); check_all();            /* its last line gone */
        snprintf(want, sizeof want, "CHECK %s: WRONG", GROUPS[i].name);
        assert(has(want));
        logged[0] = 0; line_put(l, 1); g_on[i] = 0; check_all();   /* off, but still in: only a line that may stay is no fault */
        snprintf(want, sizeof want, "CHECK %s: wanted off, WRONG", GROUPS[i].name);
        assert(has(want) == !line_is_cave(l));
    }
    /* everything that can be on together */
    static const char *const NOT[] = { "40 FPS", "720p", "PS5 preset on PS5 Pro with TAA", "Ultrawide 32:9", "FOV" };
    fresh();
    for (int i = 0; i < N_GROUPS; i++) {
        int skip = !supported_setting(&GROUPS[i]);
        for (size_t k = 0; k < sizeof NOT / sizeof NOT[0]; k++) skip |= !strcmp(GROUPS[i].name, NOT[k]);
        if (!skip) put(i, 1);
    }
    g_on[cfg_index("FOV")] = 1; g_on[cfg_index("40 FPS")] = g_40_wait = 1;
    check_all(); assert(!has("WRONG,") && !has("off, WRONG") && has(" 0 of them WRONG")); g_40_wait = 0;

    /* what is no fault: an option that is replaced, waits, or was put in by somebody else */
#define HERE(name) supported_setting(&GROUPS[idx(name)])
#define FRESH() (fresh(), look_new_game())
#define NO_FAULT() (!has("WRONG,") && !has("WRONG:") && has(" 0 of them WRONG"))
    int mm = idx("Menu music off"), mr = idx("Menu music radio");
    FRESH(); put(mm, 1); put(mr, 1); g_on[mm] = g_cfg[mm] = 0; check_all();     /* Menu Music on Radio: the lines of Off are in too */
    assert(NO_FAULT() && has("CHECK Menu music off: in for Menu music radio, 2/2 ours, ok") && has("CHECK Menu music radio: wanted on, 5/5 ours, ok"));
    logged[0] = 0; line_put(&gMM[0], 0); check_all(); assert(has("CHECK Menu music off: WRONG, 1 the game's"));   /* half of them is a fault */
    logged[0] = 0; line_put(&gMM[1], 0); check_all(); assert(has("CHECK Menu music off: WRONG, 2 the game's"));   /* and all of them */
    logged[0] = 0; line_put(&gMR[0], 0); check_all(); assert(!has("CHECK Menu music off") && has("CHECK Menu music radio: WRONG"));   /* the radio's code is not in: its own fault */
    logged[0] = 0; line_put(&gMR[0], 1); line_put(&gMM[1], 1); line_put(&gMM[0], 1); put(mr, 0); check_all(); assert(has("CHECK Menu music off: wanted off, WRONG: 2 of 2"));
    static const char *const TWO[4][2] = { { "60 FPS", "40 FPS" }, { "1080p", "720p" }, { "Ultrawide 21:9", "Ultrawide 32:9" },
                                           { "PS5 preset on PS5 Pro with PSSR", "PS5 preset on PS5 Pro with TAA" } };
    for (int i = 0; i < 4; i++) {                              /* both choices of one row on in settings.txt: the first is in the game */
        int a = idx(TWO[i][0]), b = idx(TWO[i][1]);
        if (!HERE(TWO[i][0]) || !HERE(TWO[i][1])) continue;
        FRESH(); put(a, 1); g_on[b] = 1; check_all();
        char want[128]; snprintf(want, sizeof want, "CHECK %s: wanted on, left out (", TWO[i][1]);
        assert(NO_FAULT() && has(want));
        FRESH(); put(b, 1); g_on[b] = 0; put(a, 1); check_all(); assert(NO_FAULT());   /* switched from the second to the first */
    }
    if (HERE("Ultrawide 21:9") && HERE("FOV")) {
        int uw = idx("Ultrawide 21:9"), wide = idx("Ultrawide 32:9"), fov = idx("FOV");
        fresh(); put(uw, 1); g_on[fov] = 1; look_new_game(); check_all(); assert(NO_FAULT() && has("CHECK FOV: wanted on, left out (Ultrawide is on)"));
        logged[0] = 0; g_on[uw] = 0; line_put(&gW21[1], 0); check_all();       /* its row off: cave and aspect site stay, FOV was never in */
        assert(NO_FAULT() && has("CHECK FOV: wanted on, left out (Ultrawide was on when the game started"));
        FRESH(); g_on[fov] = 1; check_all(); assert(has("CHECK FOV: WRONG, 6 the game's"));   /* without Ultrawide it is one */
        FRESH(); put(uw, 1); g_on[uw] = 0; g_on[wide] = 1; check_all(); assert(has("CHECK Ultrawide 32:9: WRONG, 0 the game's, 1 neither"));   /* the other aspect */
    }
    FRESH(); g_on[mr] = 1; g_own = 0; g_own_pending = 1; check_all(); assert(NO_FAULT() && has("left out (its memory block is not made yet)"));
    logged[0] = 0; g_own_pending = 0; check_all(); assert(has("(its memory block could not be made)")); g_own = 1;
    int nv = idx("No Vignette"), mb = idx("No Motion Blur"), tab_at = idx("Unlock hidden settings");
    FRESH(); g_on[nv] = 1; for (int k = 0; k < N_LINES(g3_xml); k++) line_put(&g3_xml[k], 1);
    check_all(); assert(NO_FAULT() && has("CHECK No Vignette: wanted on, in as another tool's patch, ok"));
    logged[0] = 0; line_put(&g3_xml[0], 0); check_all(); assert(has("CHECK No Vignette: WRONG"));
    FRESH(); put(mb, 1); g_on[mb] = 0; check_all(); assert(NO_FAULT() && has("CHECK No Motion Blur: wanted off, 1 of 1 still in from before"));
    g_on[mb] = 1; look_tick(); g_on[mb] = 0; logged[0] = 0; check_all(); assert(has("CHECK No Motion Blur: wanted off, WRONG"));   /* this run had it on */
    FRESH(); image[gMB[0].rva] ^= 0x5A; check_all(); assert(NO_FAULT() && has("No Motion Blur: wanted off, and 1 of 1 places hold neither"));
    FRESH(); g_guard_told = 1ull << nv; check_all(); assert(NO_FAULT() && has("CHECK No Vignette: off, another mod wrote")); g_guard_told = 0;
    FRESH(); g_on[tab_at] = 1; check_left("Unlock hidden settings", "another tab"); check_all();
    assert(NO_FAULT() && has("CHECK Unlock hidden settings: wanted on, left out (another tab)"));
    logged[0] = 0; put(tab_at, 1); check_all(); assert(NO_FAULT() && !has("another tab"));

    /* a row that acts from the next start: what this game has, and what comes */
#define SAYS(on, cfg, text) (FRESH(), put(nv, on), g_cfg[nv] = cfg, check_all(), NO_FAULT() && has(text))
    assert(SAYS(1, 0, "CHECK No Vignette: wanted on, 6/6 ours, ok; off from the next game start\n") || N_LINES(g3) != 6);
    assert(SAYS(0, 1, "CHECK No Vignette: off in this game; on from the next game start\n"));
    assert(SAYS(1, 1, ", ok\n") && !has("next game start") && SAYS(0, 0, "CHECK end") && !has("CHECK No Vignette"));
    g_only_tab = 1; assert(SAYS(0, 1, "CHECK end") && !has("next game start")); g_only_tab = 0;      /* a safe start says it for all */
    FRESH(); put(tab_at, 1); g_cfg[tab_at] = 0; check_all(); assert(has("off from the next game start"));
    logged[0] = 0; put(idx("Custom radio"), 1); check_all(); assert(!has("next game start"));       /* it keeps the tab */
    FRESH(); g_on[uc] = 1; g_uc_off = "a reason"; check_all(); assert(NO_FAULT() && has("CHECK Uncensored: wanted on, left out (a reason); off from the next game start"));
    g_uc_off = NULL;

    /* a CHECK in slices: every one short, the same lines as in one go, a row changed in between is no fault */
    static char whole[sizeof logged];
    FRESH(); put(tab_at, 1); put(nv, 1); put(mm, 1); put(mr, 1); check_all(); strcpy(whole, logged); *strstr(whole, "CHECK end") = 0;
    logged[0] = 0; read_ms = 1; check_start(); int rounds = 0;
    for (; g_ck.part; rounds++) { int64_t t = clock_ms; check_step(); assert(clock_ms - t <= CHECK_SLICE + 1); }
    assert(rounds > 20 && !strncmp(logged, whole, strlen(whole)) && has("CHECK end: "));
    for (int at_step = 0; at_step < rounds; at_step++) {
        FRESH(); put(tab_at, 1); put(nv, 1); put(mm, 1); put(mr, 1); check_start();
        for (int i = 0; g_ck.part; i++) { if (i == at_step) { put(nv, 0); put(mr, 0); put(mm, 0); put(mb, 1); } check_step(); }
        assert(NO_FAULT());
    }
    FRESH(); put(tab_at, 1); check_start(); check_step(); check_step(); dead_reads = 0; gone = 1; check_step(); assert(!g_ck.part && !dead_reads); gone = 0;
    read_ms = 0;
    int late = 0; for (int i = 0; i < 5; i++) assert(!check_late(&late, 1, 5)); assert(check_late(&late, 1, 5) && !check_late(&late, 0, 5) && !check_late(&late, 1, 5));

    /* the game closes while a CHECK reads it: nothing goes on through its page tables but the option it was at */
    logged[0] = 0; gone_in = 1; check_all(); assert(gone && dead_reads < 20 && !has("option(s) off"));
    dead_reads = 0; look_values(); assert(!dead_reads); gone = 0;

    FRESH(); check_value("Color filter", CHECK_WAITS, "the game's now"); check_value("FOV", 1, "100"); check_none("FOV"); g_on[idx("FOV")] = 1; check_all();
    assert(has("CHECK Color filter: the game's now\n") && !has("FOV: 100"));
    fresh(); check_value("Rain fix", 1, "%d of %d types", 24, 24); check_ran("Freecam", 7);
    check_ran("Freecam", 9); check_value("Some row", 0, "asked 3, holds 4"); check_all();
    assert(has("CHECK Some row: asked 3, holds 4, WRONG") && !has("CHECK Rain fix") && !has("CHECK Freecam: its"));   /* the last two are off */

    /* once a second: in the game, values, frame rate, first CHECK after 60 s, 2 s after a row */
    fresh(); look_new_game(); look_tick(); assert(!g_play_s && !logged[0]);
    clock_ms += 1000; g_check_at = 0; check_row("No Bloom", "on"); assert(!g_check_at);
    word(PLAYER_PED, 0x880000000ull, 8); word(FRAME_US, 16667, 4); word(FRAMELOCK, 2, 1);
    uint32_t frames = 100;
    for (int i = 0; i < 59; i++) {
        word(FRAME_COUNT, frames += 60, 4); clock_ms += 1000; look_tick();
        if (i == 20) check_row("No Bloom", "off");             /* a row this early waits for the first CHECK */
    }
    assert(g_play_s == 59 && has("In the game") && has("LOOK frame time in us") && !has("CHECK:"));
    check_row("No Bloom", "on"); assert(!has("CHECK:"));
    for (int i = 0; i < 2; i++) { word(FRAME_COUNT, frames += 60, 4); clock_ms += 1000; look_tick(); }
    assert(has("CHECK:") && has("FPS: 60.0 in the last minute, slowest second 60.0, 0 s without a new picture (frame lock 0x02"));
    logged[0] = 0; check_row("No Bloom", "off"); check_row("No Bloom", "on");
    for (int i = 0; i < 2; i++) { word(FRAME_COUNT, frames += 60, 4); clock_ms += 1000; look_tick(); }
    assert(has("CHECK:"));                                    /* 2 s after a later one */
    logged[0] = 0; look_end(); assert(has("after 63 s in the game. Last row changed: No Bloom: on, 2 s before"));

    /* the speed of the game, from its own clock: a line after 60 s of play, one after 240 more, none for time that is no play */
    static const struct { int clock, rate, hz; const char *line; } SPEED[] = {
        { 1000, 1, 1, "Game speed: 1.00 of real time over 60 s of play, right (Frame Rate: 40 FPS, 120 Hz on)\n" },
        { 2000, -1, 1, "Game speed: 2.00 of real time over 60 s of play, TOO FAST (Frame Rate: 30 FPS, 120 Hz on)\n" },
        { 1040, -1, 0, "Game speed: 1.04 of real time over 60 s of play, right (Frame Rate: 30 FPS, 120 Hz off)\n" },   /* seen on the console */
        { 1100, 0, 1, "Game speed: 1.10 of real time over 60 s of play, right" }, { 1110, 0, 1, "Game speed: 1.11 of real time over 60 s of play, TOO FAST" },
        { 900, 0, 0, "Game speed: 0.90 of real time over 60 s of play, right" },
        { 890, 0, 0, "Game speed: 0.89 of real time over 60 s of play, slower (slow motion in the game does that too) (Frame Rate: 60 FPS, 120 Hz off)\n" },
        { 999, 0, 0, "Game speed: 1.00 of real time" }, { 0, 0, 0, NULL }, { 200, 0, 0, NULL }, { 5000, 0, 0, NULL } };           /* a clock that stands still, slow motion, nonsense */
    for (size_t i = 0; i < sizeof SPEED / sizeof *SPEED; i++) {
        uint32_t c = 0xFFFFFF00u, pics = 7;                     /* the clock passes its end on the way */
        fresh(); look_new_game(); word(PLAYER_PED, 0x880000000ull, 8); rate = SPEED[i].rate; at120 = SPEED[i].hz;
#define SECOND(ms, n) (word(FRAME_COUNT - 4, c += (uint32_t)(ms), 4), word(FRAME_COUNT, pics += (n), 4), clock_ms += 1000, look_tick())
        for (int k = 0; k < 60; k++) SECOND(SPEED[i].clock, 40);
        assert(!has("Game speed"));                             /* the first look is no second yet */
        SECOND(SPEED[i].clock, 40);
        assert(SPEED[i].line ? has(SPEED[i].line) : !has("Game speed"));
        if (i) continue;
        logged[0] = 0;
        for (int k = 0; k < 100; k++) SECOND(0, 0);             /* the pause menu */
        for (int k = 0; k < 10; k++) SECOND(100, 40);           /* the weapon wheel */
        c = 5000; SECOND(0, 40); c = 900000; SECOND(0, 40);     /* a save loaded: the clock starts again or jumps */
        word(PLAYER_PED, 0, 8); for (int k = 0; k < 50; k++) SECOND(3000, 40);     /* no player: loading */
        word(PLAYER_PED, 0x880000000ull, 8); SECOND(9000, 40);
        for (int k = 0; k < 239; k++) { SECOND(1000, 40); if (k == 100) SECOND(50000, 0); }   /* a pause in which the clock runs on */
        assert(!has("Game speed"));
        SECOND(1000, 40); assert(has("Game speed: 1.00 of real time over 240 s of play, right"));
        logged[0] = 0; for (int k = 0; k < 900; k++) SECOND(1000, 40);
        assert(!has("Game speed"));                             /* two lines per game */
        look_new_game(); for (int k = 0; k < 61; k++) SECOND(1000, 40);
        assert(has("over 60 s of play"));                       /* and again in the next one */
    }
    rate = -1; at120 = 0;

    assert(!strncmp(text_id("My secret song"), "14 bytes, ", 10) && !strstr(text_id("My secret song"), "secret"));

    /* the score: Jason in the second group, an empty slot with his number before it */
    fresh(); word(PROFILES, HEAP, 8);
    uint32_t groups = 2, jason = 0x257E5BACu; uint64_t data = HEAP + 0x1000; float s = -20;
    memset(heap, 0, sizeof heap); memcpy(heap + 0x148, &groups, 4); memcpy(heap + 0x150, &data, 8);
    memset(heap + 0x1000, 0x80, 16); memcpy(heap + 0x1000 + 0x10, &jason, 4);
    uint8_t *g2 = heap + 0x1000 + PROFILE_GROUP;
    memset(g2, 0x80, 16); g2[3] = 0x2C; memcpy(g2 + 0x10 + 3 * 0x170, &jason, 4); memcpy(g2 + 0x10 + 3 * 0x170 + 0x14C, &s, 4);
    look_new_game(); score_tick(); assert(has("Criminal profile: Jason -20.0\n") && !has("Lucia"));
    logged[0] = 0; score_tick(); assert(!logged[0]);
    s = -40; memcpy(g2 + 0x10 + 3 * 0x170 + 0x14C, &s, 4); score_tick(); assert(has("Jason -40.0, was -20.0"));

    /* safe start: a crash costs one start, a game that was closed none; the ones after a safe start have everything, however short they are */
    fresh(); look_new_game(); put(0, 1);
    int tab = cfg_index("Unlock hidden settings"), closefix = cfg_index("Close game fix");
#define ALL_ON() (g_on[0] = g_on[tab] = g_on[closefix] = 1)
#define MARK (!access(SAFE_FILE, F_OK))
    ALL_ON(); safe_begin(); assert(!g_only_tab && g_marked && !notes && g_on[0] && MARK);
    g_found_running = 1; safe_begin(); assert(!g_only_tab && g_marked && !notes);         /* the payload again, same game */
    g_found_running = 0; g_left_game = g_pid; safe_begin(); assert(!g_only_tab && g_marked && !notes && !g_left_game);   /* run_game left it for a moment */
    safe_begin();                                                                         /* nobody saw that game end: the console went off */
    assert(g_only_tab && notes == 1 && !g_on[0] && g_on[tab] && g_on[closefix] && !g_marked && !MARK);
    assert(strstr(last_note, "GTA VI crashed at its last start, or the console went off") && strstr(last_note, "Your options are back at the next start"));
    for (int i = 0; i < 2; i++) {                                                         /* left for a moment, twice: it stays the safe start it is, and nobody is told again */
        ALL_ON(); g_left_game = g_pid; logged[0] = 0; safe_begin(); assert(g_only_tab && notes == 1 && !g_on[0] && g_on[tab] && g_on[closefix] && !g_marked && !MARK && has("still the same game"));
    }
    safe_end(END_CRASHED); assert(!MARK);                                                 /* a safe start leaves no mark, whatever becomes of it */
    g_left_game = g_pid + 1;                                                              /* left, and it ended before it was met again: the next one is another game */
    ALL_ON(); safe_begin(); assert(!g_only_tab && g_on[0] && g_marked);
    safe_begin(); assert(g_only_tab); safe_end(END_CLOSED);                               /* a safe start ended; the game after it is left before it came to safe_begin, and met again */
    g_pid++; g_left_game = g_pid; ALL_ON(); logged[0] = 0; safe_begin(); assert(!g_only_tab && g_on[0] && g_marked && MARK && !has("still the same game"));
    safe_begin(); assert(g_only_tab); ALL_ON(); safe_begin(); assert(!g_only_tab);        /* a safe start, and a game with the same pid that is none: left and met again it is none either */
    ALL_ON(); g_left_game = g_pid; safe_begin(); assert(!g_only_tab && g_on[0] && g_marked);
    static const int HOW[] = { END_CRASHED, END_UNKNOWN };
    for (int i = 0; i < 2; i++) {
        logged[0] = 0; safe_end(HOW[i]); assert(MARK && !g_marked && has("the next start is a safe one"));
        safe_end(END_CLOSED); assert(MARK);                                               /* a game that wrote no mark takes none away */
        ALL_ON(); safe_begin(); assert(g_only_tab && !g_on[0] && !g_marked);
        ALL_ON(); safe_begin(); assert(!g_only_tab && g_marked);
    }
    for (int i = 0; i < 3; i++) {                                                         /* closed early again and again */
        logged[0] = 0; safe_end(END_CLOSED); assert(!MARK && !g_marked && has("closed before 90 s of play, mark removed"));
        ALL_ON(); safe_begin(); assert(!g_only_tab && g_on[0] && g_marked);
    }
    g_play_s = SAFE_PLAY_S - 1; safe_tick(); assert(MARK);
    g_play_s++; safe_tick(); assert(!MARK && !g_marked);
    logged[0] = 0; safe_end(END_CRASHED); assert(!logged[0]);                             /* it ran long enough: a crash now says nothing about the start */
    ALL_ON(); safe_begin(); assert(!g_only_tab && g_on[0]);
    g_play_s = 0; age_ms = SAFE_LONG_MS; safe_tick(); assert(!MARK);
    fclose(fopen(SAFE_FILE, "w")); ALL_ON(); safe_begin(); assert(!g_only_tab);           /* an empty mark is none */
    { FILE *g = fopen(SAFE_FILE, "w"); fputs("no number", g); fclose(g); } ALL_ON(); safe_begin(); assert(!g_only_tab && g_marked);
    age_ms = 1000; g_found_running = 1; ALL_ON(); safe_begin(); assert(g_only_tab && !g_marked);                /* the payload came late, and the mark is an older game's */
    g_found_running = 0;
    ALL_ON(); g_on[tab] = g_on[closefix] = 0; safe_begin();                               /* both off in settings.txt: a safe start has them all the same */
    assert(g_marked && !g_on[tab]); g_on[tab] = g_on[closefix] = 0; safe_begin(); assert(g_only_tab && g_on[tab] && g_on[closefix] && !g_on[0]);
    sync_fails = 1;                                                                       /* a write that reports an error leaves no mark behind */
    for (int i = 0; i < 3; i++) { ALL_ON(); safe_begin(); assert(!g_only_tab && !g_marked && !MARK); }
    sync_fails = 0; g_play_s = 0; age_ms = 1000; ALL_ON(); safe_begin(); assert(g_marked);
    age_ms = 299000; safe_tick(); assert(g_marked);                                       /* five minutes in the main menu are enough */
    age_ms = 301000; safe_tick(); assert(!g_marked && !MARK);
    look_top(); assert(has("settings.txt on: ") && has("settings.txt off: "));
    assert(!chdir("/") && !rmdir(dir));
    puts("look: first look, every option's CHECK, frame rate, score, values, safe start");
    return 0;
}
