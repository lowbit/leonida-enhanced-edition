/* needs: HAS_WORLD */
/* The code that runs in the game's weather update, run for real: asm/weather_req.asm and, where the version has it, the
   Weather fix's season code. The patch lines go into a block laid out like the game, the game's functions are stand-ins
   in C, and the payload's wf_tick and world_tick work on the same memory. x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"

static uint64_t g_base;
static int g_own = 1, g_on[1] = {1}, stops;
static int64_t ms;
static char logs[1 << 16], last_note[256];
static uint8_t *at(uint32_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static int cf_prd(void *c, uint64_t a, void *p, size_t n) { (void)c; memcpy(p, (void *)(uintptr_t)a, n); return 0; }
static uint32_t wrote[4096]; static int nwrote;                 /* what the payload wrote to the game */
static int cf_pwr(void *c, uint64_t a, const void *p, size_t n) {
    (void)c; assert(nwrote < 4096); wrote[nwrote++] = (uint32_t)(a - g_base); memcpy((void *)(uintptr_t)a, p, n); return 0;
}
static int cfg_index(const char *k) { return !strcmp(k, "Weather fix") ? 0 : -1; }
static int64_t now_ms(void) { return ms; }
static int64_t wf_latest_save(void) { return 0; }
static void lg(const char *f, ...) {
    size_t n = strlen(logs); va_list a; va_start(a, f);
    vsnprintf(logs + n, sizeof logs - n, f, a); va_end(a); strncat(logs, "\n", sizeof logs - strlen(logs) - 1);
}
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int row_here(uint32_t rva, uint32_t key) { (void)rva; (void)key; return 1; }
/* vipatch.c / live_code.h, on this block */
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int hexb(const char *h, uint8_t *o) { int n = 0; unsigned v; while (h[0] && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; } return n; }
static int lines_state(const struct pline *l, int n) {
    int orig = 0, done = 0; uint8_t b[1024];
    for (int i = 0; i < n; i++) {
        hexb(l[i].orig, b); int o = !memcmp(b, at(l[i].rva), l[i].n); hexb(l[i].new_, b); int d = !memcmp(b, at(l[i].rva), l[i].n);
        orig += o; done += d;
    }
    return orig == n ? S_ORIG : done == n ? S_DONE : S_MIXED;
}
static int lines_write(const struct pline *l, int n, int on) { for (int i = 0; i < n; i++) hexb(on ? l[i].new_ : l[i].orig, at(l[i].rva)); return 0; }
static int is_cave(const struct pline *l) { return strspn(l->orig, "0") == 2 * l->n; }
static int live_state(const struct pline *l, int n) {
    int on = 1, off = 1;
    for (int i = 0; i < n; i++) {
        int s = lines_state(&l[i], 1);
        if (s == S_MIXED) return -1;
        if (s == S_DONE && !is_cave(&l[i])) off = 0;
        if (s == S_ORIG) on = 0;
    }
    return on ? 1 : off ? 0 : -1;
}
static int live_write(const struct pline *l, int n, int on) {
    for (int i = 0; i < n; i++) if (lines_state(&l[i], 1) == S_MIXED) return -1;
    for (int i = 0; i < n; i++) if (on || !is_cave(&l[i])) lines_write(&l[i], 1, on);
    return 0;
}
static int game_stop(void) { stops++; return 0; }
static void game_cont(void) { stops--; }
#include "world_rows.h"
#pragma GCC diagnostic pop

/* ---------------------------------------------------------------- the game */
#define I32(rva) (*(int32_t *)at(rva))
static int locked, switches, settypes, paths[2];
static uint32_t lock_at;
#define ALIGNED() assert(!((uintptr_t)__builtin_frame_address(0) & 15))
/* a stand-in leaves nothing in the registers a function may use */
#define TRASH() __asm__ volatile("mov $-1, %%rcx; mov %%rcx, %%rdx; mov %%rcx, %%rsi; mov %%rcx, %%rdi; mov %%rcx, %%r8; " \
                                 "mov %%rcx, %%r9; mov %%rcx, %%r10; mov %%rcx, %%r11" ::: "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11")
static void game_lock(uint64_t cs) { ALIGNED(); assert(!locked); locked = 1; lock_at = (uint32_t)(cs - g_base); TRASH(); }
static void game_unlock(uint64_t cs) { ALIGNED(); assert(locked && lock_at == cs - g_base); locked = 0; TRASH(); }
static int stubborn;                        /* the switch does nothing */
static const uint32_t SETS[4] = { 0x3eac282a, 0x6a4fdbc9, 0x91f6d955, 0x6c51f409 };
static const uint32_t CYCLES[4][2] = { {0xb0dcb669, 0xd74c17e3}, {0x011cfbc6, 0x6f9d6d8a}, {0xe402eeea, 0x968b63d3}, {0xb0f34e0c, 0x2f8a57a0} };
__attribute__((unused)) static void game_switch(uint32_t set, uint32_t cycle) {
    ALIGNED(); assert(locked && lock_at == WR_SCRIPTCS); switches++;
    for (int s = 0; s < 4 && !stubborn; s++) for (int c = 0; c < 2; c++) if (SETS[s] == set && CYCLES[s][c] == cycle) {
        I32(WF_ACTIVE) = s; I32(WF_ACTIVE + 4) = c; I32(WF_DAYOFS) = I32(WF_DAYOFS + 4) = 0;
    }
    TRASH();
}
static void game_settype(uint32_t type, uint32_t zero) { ALIGNED(); assert(locked && lock_at == WR_SCRIPTCS && !zero && type < 46); settypes++; TRASH(); }
static void game_setclock(uint32_t h, uint32_t m, uint32_t s) {
    ALIGNED(); assert(locked && lock_at == WR_CLOCKCS && h < 24 && !m && !s);
    struct wf_clock *c = (struct wf_clock *)at(WF_CLOCK); c->hour = (int)h; c->minute = c->second = c->ms = 0; TRASH();
}
/* one frame: into the update at `entry` with every register filled and rsp aligned; the two ways on are a ret each */
__attribute__((visibility("hidden"))) uint64_t g_in[15], g_out[15], g_entry;
__asm__(".text\n.globl run_update\nrun_update:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15\n"     /* rsp = 16 n + 8 */
        "lea g_in(%rip), %rax\n"
        "mov 8(%rax), %rbx; mov 16(%rax), %rcx; mov 24(%rax), %rdx; mov 32(%rax), %rsi; mov 40(%rax), %rdi; mov 48(%rax), %rbp\n"
        "mov 56(%rax), %r8; mov 64(%rax), %r9; mov 72(%rax), %r10; mov 80(%rax), %r11; mov 88(%rax), %r12; mov 96(%rax), %r13\n"
        "mov 104(%rax), %r14; mov 112(%rax), %r15; mov (%rax), %rax\n"
        "sub $8, %rsp; lea 1f(%rip), %rax; mov %rax, (%rsp); mov g_in(%rip), %rax; jmp *g_entry(%rip)\n"   /* return address: rsp = 16 n */
        "1: push %rax; lea g_out(%rip), %rax\n"
        "mov %rbx, 8(%rax); mov %rcx, 16(%rax); mov %rdx, 24(%rax); mov %rsi, 32(%rax); mov %rdi, 40(%rax); mov %rbp, 48(%rax)\n"
        "mov %r8, 56(%rax); mov %r9, 64(%rax); mov %r10, 72(%rax); mov %r11, 80(%rax); mov %r12, 88(%rax); mov %r13, 96(%rax)\n"
        "mov %r14, 104(%rax); mov %r15, 112(%rax); pop %rcx; mov %rcx, (%rax)\n"
        "pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void run_update(void);
static void stub(uint32_t rva, void *f) { uint8_t b[12] = { 0x48, 0xB8, 0,0,0,0,0,0,0,0, 0xFF, 0xE0 }; memcpy(b + 2, &f, 8); memcpy(at(rva), b, 12); }
static void way_on(uint32_t rva, int *count) {           /* inc dword [count]; ret, through an absolute address kept in the block */
    uint8_t b[32] = { 0x50, 0x48, 0xB8, 0,0,0,0,0,0,0,0, 0xFF, 0x00, 0x58, 0xC3 }; memcpy(b + 3, &count, 8); memcpy(at(rva), b, 15);
}
#define SITE gWR[N_LINES(gWR) - 1].rva
#ifdef SE_KEY
#define FIRST gSE[1].rva
#define COMPARED SE_CMP
#else
#define FIRST SITE
#endif
static void frame(void) {
    int zero = 0, before[2] = { paths[0], paths[1] };
#ifdef SE_KEY
    static int flip; I32(COMPARED) = flip = !flip; zero = !flip;
    g_entry = g_base + FIRST;
#else
    static int flip; flip = !flip; zero = !flip;         /* the compare before the site: here as code that sets the flags */
    uint8_t b[7] = { 0x83, 0x3D, 0, 0, 0, 0, 0 }; int32_t rel = (int32_t)(0xE82F000 - SITE); memcpy(b + 2, &rel, 4); memcpy(at(SITE - 7), b, 7);
    I32(0xE82F000) = flip; g_entry = g_base + SITE - 7;
#endif
    for (int i = 0; i < 15; i++) g_in[i] = 0x1111111111111111ull * (unsigned)(i + 1);
    run_update();
    assert(!locked && paths[0] == before[0] + zero && paths[1] == before[1] + !zero);   /* the game's own branch is kept */
    static const int kept[] = { 1, 6, 11, 12, 13, 14 };                                 /* rbx rbp r12 to r15 */
    for (unsigned i = 0; i < 6; i++) assert(g_in[kept[i]] == g_out[kept[i]]);
#ifdef SE_KEY
    if (lines_state(&gSE[1], 1) != S_ORIG) return;       /* the season code may use the others: the update has nothing in them */
#endif
    for (int i = 0; i < 15; i++) assert(g_in[i] == g_out[i]);
}
static int sched = 19;
static void seconds(int n) {
    struct wf_clock *c = (struct wf_clock *)at(WF_CLOCK);
    while (n--) {
        for (int f = 0; f < 60; f++) frame();
        c->second += 29; if (c->second > 59) { c->second -= 60; c->minute++; } if (c->minute > 59) { c->minute = 0; c->hour++; } if (c->hour > 23) { c->hour = 0; c->day++; }
        if (I32(WF_PINNED) < 0) I32(WR_CUR) = I32(WR_CUR + 4) = sched;
        ms += 1000;
        wf_tick(); world_tick();
    }
}
static void story(uint32_t flag) {                        /* the story flags after a load: this one and one of no meaning */
    memset(at(0xE820000), 0, 32 * 12);
    if (!flag) return;
    const uint32_t f[2] = { flag ^ 0x20, flag };          /* same slot first: the search has to go on */
    for (int i = 0; i < 2; i++) for (uint32_t k = f[i] & 31;; k = (k + 1) & 31) if (!*(uint32_t *)at(0xE820000 + k * 12)) { *(uint32_t *)at(0xE820000 + k * 12) = f[i]; break; }
}
static void season(int set, int cycle, int offset) { I32(WF_ACTIVE) = set; I32(WF_ACTIVE + 4) = cycle; I32(WF_DAYOFS) = offset; }
__attribute__((unused)) static int is(int set, int cycle) { return I32(WF_ACTIVE) == set && I32(WF_ACTIVE + 4) == cycle; }
__attribute__((unused)) static int payload_wrote(uint32_t rva) { int n = 0; for (int i = 0; i < nwrote; i++) n += wrote[i] == rva; return n; }
static void game(void) {                                  /* a new game at the title screen, tables loaded */
    static const uint32_t areas[][2] = { {WX_TYPES, 0x800}, {WF_CLOCK, 32}, {WF_FLAGS, 16}, {0xE818000, 0x1000}, {0xE820000, 0x4000}, {OWNTOG_VAL_0, 0x100} };
    for (unsigned i = 0; i < sizeof areas / sizeof *areas; i++) memset(at(areas[i][0]), 0, areas[i][1]);
    lines_write(gWR, N_LINES(gWR), 0);
#ifdef SE_KEY
    lines_write(gSE, N_LINES(gSE), 0);
    memset(at(SE_KEY), 0, 8);
#endif
    stub(GAME_LOCK, (void *)game_lock); stub(GAME_UNLOCK, (void *)game_unlock);
    stub(WR_SETTYPE, (void *)game_settype); stub(WR_SETCLOCK, (void *)game_setclock);
    way_on(WR_JE_TAKEN, &paths[0]); way_on(WR_JE_NEXT, &paths[1]);
    *(struct wf_clock *)at(WF_CLOCK) = (struct wf_clock){0,1,0,2019,12,0,0,0};
    I32(WX_TYPES) = 46; I32(WX_TYPES + 4) = 25; *(uint64_t *)at(WX_TYPES + 0x38) = g_base + 0xE821000;
    for (int v = 1; v < 18; v++) *(uint32_t *)at(0xE821000 + (uint32_t)(20 + v) * 0x38) = joaat_l(WR_KEY[v]);
    *(uint16_t *)at(WF_SETS - 8) = 181; *(uint16_t *)at(WF_SETS + 8) = 4; *(uint64_t *)at(WF_SETS) = g_base + 0xE822000;
    for (uint32_t i = 0; i < 4; i++) {
        *(struct wf_set *)at(0xE822000 + i * 24) = (struct wf_set){ .name = SETS[i], .n = 2, .cycles = g_base + 0xE822100 + i * 80 };
        for (uint32_t k = 0; k < 2; k++) *(struct wf_cycle *)at(0xE822100 + i * 80 + k * 40) = (struct wf_cycle){ .name = CYCLES[i][k], .n = 52, .days = 1 };
    }
    I32(WF_FLAGS) = 32; *(uint64_t *)at(WF_FLAGS + 8) = g_base + 0xE820000;
    I32(WF_PINNED) = I32(WF_TARGET) = I32(WR_OVER) = I32(WR_BLEND) = I32(WR_BLEND + 4) = -1;
    g_on[0] = 1; switches = settypes = nwrote = stubborn = 0; logs[0] = last_note[0] = 0; sched = 19;
    se_reset(); wf_reset(); world_reset();
}
static void load(int hour, uint32_t flag, int set, int cycle, int offset) {
    *(struct wf_clock *)at(WF_CLOCK) = (struct wf_clock){2,17,7,2019,hour,0,0,0};
    story(flag); season(set, cycle, offset);
}
#define SUMMER 0x47b03a5cu
#define SPRING1 0x35c1167eu

/* ---------------------------------------------------------------- the rows' requests */
static void requests(void) {
    game(); g_on[0] = 0; load(16, SUMMER, 2, 0, 0);
    seconds(5); assert(live_state(gWR, N_LINES(gWR)) == 0 && !nwrote);
    I32(OWNTOG_VAL_46) = 13; seconds(5);
    assert(live_state(gWR, N_LINES(gWR)) == 1 && settypes == 1);
    assert(I32(WF_PINNED) == 33 && I32(WR_CUR) == 33 && I32(WR_CUR + 4) == 33 && I32(WF_TARGET) == -1 && !I32(WF_HOLD));
    assert(*at(WR_SNAP) == 1 && *(uint16_t *)at(WR_FLAGS) == 0x100 && !strcmp(last_note, "Weather: Thunderstorm"));
    I32(OWNTOG_VAL_47) = 7; seconds(3); assert(((struct wf_clock *)at(WF_CLOCK))->hour == 7);
    I32(WF_PINNED) = 24; I32(OWNTOG_VAL_46) = 0; seconds(4);     /* a script's pin by now: it stays */
    assert(I32(WF_PINNED) == 24 && !((struct wr_box *)at(WR_BOX))->owned);
    I32(WF_PINNED) = -1; I32(OWNTOG_VAL_46) = 1; seconds(8); assert(I32(WF_PINNED) == 21);
    I32(OWNTOG_VAL_46) = 0; seconds(4); assert(I32(WF_PINNED) == -1 && live_state(gWR, N_LINES(gWR)) == 0);
    /* asked for, then a script takes the weather before the frame: refused in the game */
    lines_write(gWR, N_LINES(gWR), 1);
    *(struct wr_box *)at(WR_BOX) = (struct wr_box){ .req = 1, .type = 5, .expect = -1 };
    I32(WF_PINNED) = 24; settypes = 0; frame();
    assert(!settypes && I32(WF_PINNED) == 24 && ((struct wr_box *)at(WR_BOX))->refused == 1 && !((struct wr_box *)at(WR_BOX))->req);
}
#ifdef WR_LOOK_FIRST
static void odd_state(void) {
    static const struct { uint32_t rva; int32_t v; } bad[] = { {WR_CUR, 46}, {WR_CUR + 4, -1}, {WF_TARGET, 46}, {WF_PINNED, -2},
        {WR_OVER, 900}, {WR_BLEND, 46}, {WF_HOLD, -5}, {WF_DAYOFS, 4000}, {WX_TYPES, 513}, {WX_TYPES + 4, 0}, {WR_CUR + 0x40, 7} };
    for (unsigned i = 0; i < sizeof bad / sizeof *bad; i++) {
        game(); g_on[0] = 0; load(16, SUMMER, 2, 0, 0); seconds(1);
        I32(OWNTOG_VAL_46) = 13; I32(OWNTOG_VAL_47) = 7;
        int32_t was = I32(bad[i].rva);
        for (int k = 0; k < 5; k++) { I32(bad[i].rva) = bad[i].v; ms += 1000; world_tick(); }
        assert(!nwrote && live_state(gWR, N_LINES(gWR)) == 0 && strstr(logs, "looks wrong"));
        assert(!strstr(strstr(logs, "looks wrong") + 1, "looks wrong"));   /* said once */
        I32(bad[i].rva) = was; seconds(6); assert(settypes == 1);
    }
}
#endif

/* ---------------------------------------------------------------- the season */
#ifdef SE_KEY
static int code_in(void) { return live_state(gSE, N_LINES(gSE)); }
static int own_rule(void) { return payload_wrote(WF_ACTIVE); }
static void seasons(void) {
    stub(SE_SWITCH, (void *)game_switch);
    game(); seconds(10); assert(code_in() == 1 && !switches && strstr(logs, "season code in the game"));
    load(16, SUMMER, 1, 0, 2); frame();                   /* a wrong season with a day offset: right within the frame */
    assert(is(2, 0) && !I32(WF_DAYOFS) && switches == 1);
    seconds(5); assert(strstr(logs, "the story has Summer cycle 0, the game had 011cfbc6: put right"));
    season(1, 0, 0); frame(); assert(is(2, 0) && switches == 2);       /* the same one again soon after: once more */
    season(3, 1, 0); seconds(30); assert(is(3, 1) && switches == 2);   /* another one: the game's choice */
    season(1, 0, 0); seconds(30); assert(is(1, 0) && switches == 2);   /* long after: too */
    assert(!own_rule());

    logs[0] = 0; load(9, SUMMER, 1, 0, 2);                /* a load, the same flags: the code does not look by itself */
    for (int i = 0; i < 600; i++) frame();
    assert(is(1, 0) && switches == 2);
    seconds(12); assert(is(2, 0) && !I32(WF_DAYOFS) && switches == 3 && !own_rule() && strstr(logs, "asked to look again"));
    load(8, SUMMER, 2, 0, 3); seconds(30);                /* a load with the right season: its day offset stays */
    assert(is(2, 0) && I32(WF_DAYOFS) == 3 && switches == 3);

    season(2, 1, 0); seconds(20);                         /* a mission's season, then a time skip */
    ((struct wf_clock *)at(WF_CLOCK))->hour = 20; seconds(30);
    assert(is(2, 1) && switches == 3 && strstr(logs, "none of the story's"));

    load(20, SUMMER, 1, 1, 0); I32(WF_PINNED) = 24;       /* a leftover lock: nothing until the lock rules end it */
    seconds(60); assert(is(1, 1) && switches == 3 && I32(WF_PINNED) == 24);
    seconds(3100);                                        /* a game day and a bit */
    assert(I32(WF_PINNED) == -1);
    seconds(12); assert(is(2, 0) && !own_rule());

    story(SPRING1); frame(); assert(is(1, 1));            /* another chapter */
    story(0); frame(); assert(is(1, 1) && !*at(SE_KEY));  /* the title screen: nothing, and the next load is looked at */

    game(); load(16, SUMMER, 1, 0, 0); seconds(10); assert(is(2, 0));
    g_on[0] = 0; seconds(2); assert(!code_in() && strstr(logs, "season code out"));
    season(1, 0, 0); seconds(30); assert(is(1, 0));       /* off: the game's */
    g_on[0] = 1; seconds(8); assert(code_in() == 1 && is(2, 0));
    se_reset(); wf_reset(); logs[0] = 0; season(1, 0, 0); seconds(12);   /* a payload restart: found, not written again */
    assert(is(2, 0) && code_in() == 1 && !strstr(logs, "season code in the game") && !own_rule());

    game(); stubborn = 1; load(16, SUMMER, 1, 0, 0); seconds(20);     /* the switch does not take: 8 tries, asked once more, then quiet */
    assert(is(1, 0) && switches == 16 && strstr(logs, "NOT put right"));
}
static void taken(void) {
    game(); at(gSE[0].rva)[100] = 0x90; load(16, SUMMER, 1, 0, 0); seconds(12);     /* another mod's code in the place */
    assert(code_in() == -1 && lines_state(&gSE[1], 1) == S_ORIG && strstr(logs, "season code not in this game"));
    assert(is(2, 0) && own_rule() && !switches);                                    /* the payload's own rule */
    at(gSE[0].rva)[100] = 0;
    game(); *(uint32_t *)at(SE_KEY) = 77; load(16, SUMMER, 1, 0, 0); seconds(12);   /* its state is somebody's */
    assert(!code_in() && *(uint32_t *)at(SE_KEY) == 77 && is(2, 0) && own_rule());
    game(); load(16, SUMMER, 2, 0, 0); seconds(12); assert(code_in() == 1);
    memset(at(gSE[0].rva + 8), 0xCC, 64); ms += 1000; wf_tick();                    /* written over while it runs */
    assert(lines_state(&gSE[1], 1) == S_ORIG && !stops && !g_se_in && strstr(logs, "wrote over it"));
    seconds(5); memset(at(gSE[0].rva), 0, gSE[0].n);
    game(); g_on[0] = 0; at(FIRST)[0] = 0xE9; load(16, SUMMER, 1, 0, 0); ms += 5000; wf_tick();
    assert(!nwrote && !strstr(logs, "season code")); lines_write(&gSE[1], 1, 0);    /* off: not our business */
}
#endif
int main(void) {
    void *p = mmap((void *)0x100000000ull, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(p != MAP_FAILED); g_base = (uint64_t)(uintptr_t)p;
    requests();
#ifdef WR_LOOK_FIRST
    odd_state();
#endif
#ifdef SE_KEY
    seasons();
    taken();
#endif
    puts("The weather code runs as written" );
    return 0;
}
