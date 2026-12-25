/* needs: gHZ gHZK g0 g40 */
/* 60 and 40 FPS, 120 Hz and the speed of the game (frame_rate.h) on a simulated game. The game here does what the real one's code does
   with the places Leonida writes: its settings give the frame time, the lock and the smallest step of the clock, its pacing
   makes a number of refreshes per picture of them, and its clock counts a picture as at least that step. */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#include "this_build.h"
#pragma GCC diagnostic pop
#ifndef HAS_DATA_LOOK
#define HAS_DATA_LOOK 0
#endif

enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static uint8_t *image;
static uint64_t g_base = 0x400000, g_cr3 = 1, cr3_now = 1;
static pid_t g_pid = 1;
static int g_on[48], stopped, no_stop, notes, writes;
static uint32_t write_fails, unread;                           /* a place where that goes wrong */
static int64_t clock_ms;
static char logged[1 << 16], note[1024];
static void lg(const char *f, ...) {
    size_t k = strlen(logged);
    va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k - 1, f, a); va_end(a); strcat(logged, "\n");
}
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(note, sizeof note, f, a); va_end(a); notes++; }
static int64_t now_ms(void) { return clock_ms; }
static uint64_t proc_cr3(pid_t pid) { (void)pid; return cr3_now; }
static int own_gone(pid_t pid) { (void)pid; return cr3_now != g_cr3; }
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static void check_value(const char *name, int ok, const char *f, ...) { (void)name; (void)ok; (void)f; }
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    uint32_t rva = (uint32_t)(va - g_base);
    if (rva == unread || (wr && rva == write_fails)) return -1;
    if (wr) { writes++; memcpy(image + rva, b, n); } else memcpy(b, image + rva, n);
    return 0;
}
static int fake_kill(pid_t pid, int sig) { (void)pid; if (sig == SIGSTOP && no_stop) return -1; stopped = sig == SIGSTOP; return 0; }
static int fake_usleep(unsigned us) { (void)us; return 0; }
#define kill fake_kill
#define usleep fake_usleep
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "tab_base.h"
static int group_state(uint64_t base, const struct pgroup *g) {
    int orig = 0, done = 0;
    for (int i = 0; i < g->n; i++) {
        uint8_t o[2048], w[2048], c[2048];
        hexb(g->l[i].orig, o, sizeof o); line_new(base, &g->l[i], w, sizeof w);
        if (phys_rw(base + g->l[i].rva, c, g->l[i].n, 0)) return S_FAIL;
        orig += !memcmp(c, o, g->l[i].n); done += !memcmp(c, w, g->l[i].n);
    }
    return orig == g->n ? S_ORIG : done == g->n ? S_DONE : S_MIXED;
}
#include "live_code.h"
static int apply_group(uint64_t base, const struct pgroup *g) { (void)base; return lines_write(g->l, g->n, 1); }
#include "frame_rate.h"
#pragma GCC diagnostic pop

/* ---- the game */
#define AT(l) (image + (l).rva)
static int is_new(const struct pline *l) { return lines_state(l, 1) == S_DONE; }
static void put(uint32_t rva, uint64_t v, size_t n) { memcpy(image + rva, &v, n); }
static void put_float(uint32_t rva, float v) { memcpy(image + rva, &v, 4); }
static uint32_t game_rate = 30;                                /* what its settings ask for */
static void game_settings(void) {                              /* its start and every change of a setting: both setters, both writers of the step */
    for (int k = 3; k <= 4; k++) {
        uint32_t rate = AT(g0[k])[0] == 0xB8 ? AT(g0[k])[1] : game_rate;
        put(FRAME_US, 1000000 / rate, 4);
    }
    for (int k = 5; k <= 6; k++) image[FRAMELOCK] = AT(g40[k])[6];
    for (int k = 1; k <= 2; k++) if (!is_new(&g0[k])) put_float(SPEED_STEP->rva, 1.0f / 30);
}
static int display = 1, output = 60;                           /* 1 = the TV takes 120 Hz */
static void game_opens_screen(void) {
    uint64_t slot; memcpy(&slot, image + HZ_GOT, 8);
    if (slot != g_base + HZ_CAVE) return;
    uint32_t st; memcpy(&st, image + HZ_S + 24, 4);
    if (display) { output = 120; st = 1; } else if (!st) st = 2;     /* hzopen.asm */
    put(HZ_S + 24, st, 4);
}
/* game time per real second on a console that makes every picture in time; *pictures = how many it shows */
static float speed(float *pictures) {
    uint32_t us; float step; memcpy(&us, image + FRAME_US, 4); memcpy(&step, image + SPEED_STEP->rva, 4);
    int rate = (int)(1000000.0f / us), lock = image[FRAMELOCK], top = AT(gHZK[0])[0];
    if (lock == 0xFF) { lock = top / rate; lock = rate >= AT(gHZK[1])[0] ? 1 : lock > 4 ? 4 : lock; }
    float t = (float)lock / output;
    *pictures = 1 / t;
    return (t < step ? step : t) / t;
}
static int near(float a, float b) { return a - b < 0.02f && b - a < 0.02f; }

/* ---- one start of it with Leonida, as play_game and patch_game do it */
static int i60, i40, i120, late;
static void old_run(void) { logged[0] = note[0] = 0; notes = writes = 0; g_hz_state = 0; }
static void leonida(int rate, int hz) {
    old_run();
    memset(g_on, 0, sizeof g_on); g_on[i120] = hz; g_on[i60] = rate == 60; g_on[i40] = rate == 40;
    rate_new_game(g_base);
    uint64_t slot, cave = g_base + HZ_CAVE; memcpy(&slot, image + HZ_GOT, 8);
    if (hz_wanted() && slot != cave) {
        if (late) g_hz_off = HZ_LATE;
        else { lines_write(gHZ, N_LINES(gHZ), 1); put(HZ_S, slot, 8); phys_rw(g_base + HZ_GOT, &cave, 8, 1); }
    }
    g_hz_hook = hz_installed();
    if (!g_hz_off && !g_hz_hook) g_hz_off = "screen hook unavailable";
    if (g_on[i60] && group_state(g_base, &GROUPS[i60]) == S_ORIG && !apply_group(g_base, &GROUPS[i60])) {
        uint32_t us = 1000000 / 60;
        if (frame_data_ok()) phys_rw(g_base + FRAME_US, &us, 4, 1);
    }
    if (g_on[i40] && group_state(g_base, &GROUPS[i40]) == S_ORIG) {
        if (g_hz_off) fps40_left_out(g_hz_off); else g_40_wait = 1;
    }
}
static void seconds(int n) { while (n--) { clock_ms += 1000; hz_guard(); hz_tick(); rate_tick(); assert(!stopped); } }
static void fresh(void) {
    static const struct { const struct pline *l; int n; } ALL[] = { { ROW_LINES(g0) }, { ROW_LINES(g40) }, { ROW_LINES(gHZ) }, { ROW_LINES(gHZK) } };
    for (int i = 0; i < 4; i++) for (int k = 0; k < ALL[i].n; k++) hexb(ALL[i].l[k].orig, AT(ALL[i].l[k]), (int)ALL[i].l[k].n);
    put(HZ_GOT, 0x88033da30ull, 8); memset(image + HZ_S, 0, 0x2C);
    put(FRAME_US, 1000, 4); image[FRAMELOCK] = 0xFF;            /* the start values, both versions */
    write_fails = unread = 0; no_stop = late = 0; display = 1; output = 60; game_rate = 30;
}
/* start, screen, 120 Hz known to Leonida while the start value is still there (as seen on 01.002.001), settings read, a minute */
static float play(int rate, int hz, float *pictures) {
    if (late) { game_settings(); leonida(rate, hz); }
    else { leonida(rate, hz); game_opens_screen(); }
    seconds(3);
    if (!late) game_settings();
    seconds(60);
    return speed(pictures);
}
static int has(const char *s) { return strstr(logged, s) != NULL; }
#undef assert
#define assert(x) ((x) ? (void)0 : (fprintf(stderr, "%d: %s\nspeed %.2f, %.0f pictures, note \"%s\"\n%s\n", __LINE__, #x, (double)s, (double)p, note, logged), abort()))

int main(void) {
    float s = 0, p = 0;
    if (!(image = calloc(1, 0xE840000))) return 1;
    i60 = cfg_index("60 FPS"); i40 = cfg_index("40 FPS"); i120 = cfg_index("120 Hz");
    assert(i60 >= 0 && i40 >= 0 && i120 >= 0);
    for (int k = 0; k < 5; k++) assert(g0[k].rva == g40[k].rva && !strcmp(g0[k].orig, g40[k].orig) && (k > 2 || !strcmp(g0[k].new_, g40[k].new_)));
    float step; hexb(SPEED_STEP->orig, (uint8_t *)&step, 4); assert(step == 1.0f / 30);
    hexb(SPEED_STEP->new_, (uint8_t *)&step, 4); assert(step < 0.001f && step > 0);

    /* the game by itself, and what it does at 120 Hz with nothing else: the fault */
    fresh(); game_settings(); s = speed(&p); assert(near(s, 1) && near(p, 30));
    output = 120; s = speed(&p); assert(near(s, 2) && near(p, 60));

    /* every choice, with 120 Hz on, off, refused by the TV, and loaded late: always the right speed */
    for (int rate = 30; rate <= 60; rate += rate == 30 ? 10 : 20) for (int way = 0; way < 4; way++) {
        fresh(); display = way != 2; late = way == 3; s = play(rate, way != 1, &p);
        assert(near(s, 1));
        int at120 = way == 0 && rate != 30;
        assert(output == (at120 ? 120 : 60) && near(p, rate == 40 && !at120 ? 30 : (float)rate));
        assert(image[FRAMELOCK] == (at120 && rate == 40 ? 3 : 0xFF) && !g_steps && !has("WRONG"));
        if (at120) assert(has(rate == 40 ? "40 FPS: applied" : "each 60 FPS frame on 2 refreshes") && notes == 1 && !strcmp(note, "120 Hz on"));
        if (rate == 30) assert(!notes && !writes && (way == 1 || g_hz_off == HZ_30));   /* nothing is touched, no message */
        if (rate == 40 && !at120) assert(has("40 FPS: left out"));
    }
    /* the frame time before the settings are read: only what the game itself can have written there */
#if HAS_DATA_LOOK
    static const struct { uint32_t us; int lock, ok; } HOLDS[] = { { 1000, 0xFF, 1 }, { 0, 0xFF, 1 }, { 33333, 0xFF, 1 }, { 33333, 2, 1 }, { 25000, 3, 1 },
        { 999, 0xFF, 0 }, { 1001, 0xFF, 0 }, { 4999, 0xFF, 0 }, { 100001, 0xFF, 0 }, { 1000, 5, 0 }, { 0x3D088889, 0xFF, 0 } };
    for (size_t i = 0; i < sizeof HOLDS / sizeof *HOLDS; i++) {
        fresh(); put(FRAME_US, HOLDS[i].us, 4); image[FRAMELOCK] = (uint8_t)HOLDS[i].lock; logged[0] = 0;
        assert(frame_data_ok() == HOLDS[i].ok && has("left alone") == !HOLDS[i].ok);
    }
    fresh(); put(FRAME_US, 0x3D088889, 4); s = play(40, 1, &p);     /* 40 FPS stays out for it: the log says so, the player is told, the speed is right */
    assert(near(s, 1) && has("40 FPS: SKIPPED (its frame time is not as expected)") && strstr(note, "40 FPS could not go in. The speed"));
#endif

    /* the chosen one cannot go in although 120 Hz is on */
    for (int rate = 40; rate <= 60; rate += 20) {
        const struct pline *l = rate == 60 ? g0 : g40; int n = rate == 60 ? N_LINES(g0) : N_LINES(g40);
        char want[64]; snprintf(want, sizeof want, "%d FPS could not go in. The speed of the game stays right.", rate);
        for (int k = 0; k < n; k++) for (int how = 0; how < 2; how++) {
            fresh();
            if (how) write_fails = l[k].rva;                   /* a write that fails */
            else if (k) AT(l[k])[l[k].n - 1] ^= 0x55;          /* another mod's byte in its place */
            else put_float(l->rva, 1.0f / 90);                 /* another mod's step */
            leonida(rate, 1); game_opens_screen();
            if (how && !k) {                                   /* the step itself cannot be written: said, tried again */
                seconds(3); s = speed(&p);
                assert(notes == 2 && strstr(note, "may run too fast") && has("taking that out FAILED"));
                write_fails = 0; game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && notes == 2);
                continue;
            }
            seconds(3); game_settings(); seconds(2); s = speed(&p);
            assert(near(s, 1) && notes == 2 && strstr(note, want));
            game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && notes == 2);     /* and again after a setting was changed */
        }
        fresh(); put_float(l->rva, 1.0f / 40);                 /* another mod's step that is too large for 120 Hz */
        leonida(rate, 1); game_opens_screen(); put(FRAME_US, 33333, 4); s = speed(&p); assert(near(s, 1.5f));
        seconds(3); s = speed(&p); assert(near(s, 1) && notes == 2 && strstr(note, want));
    }
    /* 60 FPS of another mod, as ours but for its step: up to 120 pictures, each counted as 1/60 s */
    fresh(); lines_write(g0, N_LINES(g0), 1); put_float(SPEED_STEP->rva, 1.0f / 60); leonida(60, 1); game_opens_screen(); game_settings();
    s = speed(&p); assert(near(s, 2) && near(p, 120));
    seconds(3); s = speed(&p); assert(near(s, 1) && g_steps == 1);
    fresh(); lines_write(g0, N_LINES(g0), 1); put_float(SPEED_STEP->rva, 1.0f / 120); leonida(60, 1); game_opens_screen(); game_settings();
    seconds(3); s = speed(&p); assert(near(s, 1) && !g_steps);          /* small enough: left alone */
    fresh(); no_stop = 1; s = play(40, 1, &p); assert(near(s, 1) && has("could not be stopped") && strstr(note, "40 FPS could not go in. The speed"));
    /* missing without 120 Hz: 40 FPS is told, 60 FPS is in patch_game's count */
    for (int way = 0; way < 2; way++) {
        fresh(); display = way; AT(g40[4])[0] ^= 0x55; s = play(40, !way, &p); assert(near(s, 1) && output == 60 && notes == 1 && !strcmp(note, "40 FPS could not go in. See payload.log."));
        fresh(); display = way; AT(g40[4])[0] ^= 0x55; s = play(60, !way, &p); assert(near(s, 1) && output == 60 && !notes);
    }

    /* 120 Hz that comes on after Leonida gave it up: the TV refuses the first time the game opens its screen */
    for (int rate = 40; rate <= 60; rate += 20) {
        fresh(); display = 0; s = play(rate, 1, &p); display = 1; game_opens_screen(); assert(output == 120);
        seconds(1); s = speed(&p); assert(near(s, 1) && notes == (rate == 40));
    }
    /* another mod writes over the hook after the screen was opened with it: the output stays at 120 Hz */
    fresh(); leonida(40, 1); game_opens_screen(); AT(gHZ[0])[5] ^= 0x55; seconds(3); game_settings(); seconds(1); s = speed(&p);
    assert(output == 120 && near(s, 1) && has("hook taken out") && strstr(note, "40 FPS left out"));

    /* the rows changed while the game runs count from its next start; Leonida started again in the running game with them */
    for (int before = 40; before <= 60; before += 20) for (int now = 30; now <= 60; now += now == 30 ? 10 : 20) for (int hz = 0; hz < 2; hz++) {
        fresh(); play(before, 1, &p); assert(output == 120);
        leonida(now, hz); seconds(3); s = speed(&p); assert(near(s, 1) && !g_steps && has("120 Hz: on") == hz);   /* it is, whatever is chosen now */
        game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && near(p, (float)before));
        assert((now == before || now == 30) == !strstr(note, "could not go in"));
    }
    /* a game 3.0.0 left too fast: the game's own 30 at 120 Hz, or 40 FPS that did not go in */
    for (int now = 30; now <= 60; now += now == 30 ? 10 : 20) for (int hz = 0; hz < 2; hz++) {
        fresh(); lines_write(gHZ, N_LINES(gHZ), 1); put(HZ_GOT, g_base + HZ_CAVE, 8); game_opens_screen(); game_settings();
        s = speed(&p); assert(near(s, 2));
        late = 1; leonida(now, hz); seconds(3); s = speed(&p); assert(near(s, 1));
    }

    /* the game closes: nothing is written into it any more */
    fresh(); leonida(30, 1); g_hz_hook = 1; put(HZ_S + 24, 1, 4); writes = 0;
    cr3_now = 2; rate_tick(); assert(!writes); cr3_now = 1; rate_tick(); assert(writes == 1);
    /* a place that cannot be read for a moment: no verdict, no message */
    fresh(); AT(g0[4])[0] ^= 0x55; leonida(60, 1); game_opens_screen(); unread = SPEED_STEP->rva; seconds(3); assert(notes == 1);
    unread = g0[4].rva; seconds(1); s = speed(&p); assert(near(s, 1) && notes == 1);
    unread = 0; game_settings(); seconds(1); s = speed(&p); assert(near(s, 1) && notes == 2);
    /* 40 FPS into a game that has its settings already: its frame time and lock follow at once */
    fresh(); leonida(40, 1); game_opens_screen(); game_settings(); seconds(3); s = speed(&p); assert(near(s, 1) && near(p, 40) && image[FRAMELOCK] == 3);
    puts("frame rate: every choice at 60 and 120 Hz, what cannot go in, late screens, started again, the right speed in each");
    return 0;
}
