/* needs: gGY */
/* Better Aim: the real way in, Gyro Aim's code and asm/stick_aim.asm behind it (the bytes in game/<version>/), frame by frame beside a game of
   our own; then what the payload does with the two rows, stickaim.txt and the log. What the game itself does with the camera is not in here.
   x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop
#define SITE 6                 /* the line of gGY in the game's own code */
#define DEG 0.0174532925f

static uint64_t g_base;
static uint8_t *at(uint64_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }

/* ------------------------------------------------ vipatch.c, live_code.h, freecam.h and log_check.h on this block */
static int g_on[N_GROUPS], g_tab_ready = 1, g_own = 1, g_own_gone, odd, sites, notes, inverted;
static char all_logs[8000], text[200]; static int verdict;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { if (w) memcpy((void *)(uintptr_t)a, b, n); else memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { for (int i = 0; i < N_GROUPS; i++) if (!strcmp(GROUPS[i].name, k)) return i; assert(0); return -1; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int row_here(uint32_t rva, uint32_t key) { return !memcmp(at(rva), &key, 4); }
static int sights, st_odd;      /* gST: is it in, are the bytes strange */
static int live_state(const struct pline *l, int n) { if (l == gST) return st_odd ? -1 : sights; assert(l == gGY + 1 && n == SITE); return odd ? -1 : at(gGY[SITE].rva)[0] == 0xE9; }
static int live_write(const struct pline *l, int n, int on) {
    if (l == gST) { if (st_odd) return -1; assert(sights == !on); sights = on; return 0; }
    assert(live_state(l, n) == !on); sites++;
    for (int i = 1; on && i < SITE; i++) line(&gGY[i], gGY[i].new_);
    line(&gGY[SITE], on ? gGY[SITE].new_ : gGY[SITE].orig);
    return 0;
}
static int keyis(const char *k, const char *w) { return !strncmp(k, w, strlen(w)); }
static int file_set(const char *path, const char *name, int v) { FILE *f = fopen(path, "w"); assert(f); fprintf(f, "%s=%d\n", name, v); return fclose(f); }
static void lg(const char *f, ...) { size_t n = strlen(all_logs); va_list a; va_start(a, f); vsnprintf(all_logs + n, sizeof all_logs - n, f, a); va_end(a); }
static void notify(const char *f, ...) { (void)f; notes++; }
static void check_row(const char *n, const char *to) { (void)n; (void)to; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { assert(!strcmp(n, "Better aim")); verdict = ok; va_list a; va_start(a, f); assert(vsnprintf(text, 192, f, a) < 192); va_end(a); }
static void check_ran(const char *n, uint32_t c) { (void)n; (void)c; }
static int fc_inverted(void) { return inverted; }
#define DIR_ "."               /* stickaim.txt: main goes to a folder of its own */
#include "stick_aim.h"
#define BOX (*(struct sa_box *)at(SA_BOX))

/* ------------------------------------------------ one frame */
#define NAMED(type, name) __attribute__((visibility("hidden"))) type name __asm__(#name)   /* the same name on every system */
NAMED(uint64_t, g_ax); NAMED(uint64_t, g_bx); NAMED(uint64_t, g_bp); NAMED(uint64_t, g_way); NAMED(uint8_t, g_zero);
__asm__(".text\n.globl run_site\nrun_site:\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15; sub $8,%rsp\n"
        "mov g_ax(%rip),%rax; mov g_bx(%rip),%rbx; mov g_bp(%rip),%rbp; call *g_way(%rip)\n"
        "sete g_zero(%rip); mov %rax,g_ax(%rip); mov %rbx,g_bx(%rip); mov %rbp,g_bp(%rip)\n"
        "add $8,%rsp; pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n");
extern void run_site(void) __asm__("run_site");
static uint8_t *director, *view, *radio;
static _Alignas(16) uint8_t pads[0x200];
#define PADDATA (pads + 0x100)
static uint32_t us = 25000; static uint64_t clock_ = 1000000;
static void put(void *a, const void *v, size_t n) { memcpy(a, v, n); }
static void p64(void *a, uint64_t v) { put(a, &v, 8); }
static void p32(void *a, uint32_t v) { put(a, &v, 4); }
static void pf(void *a, float v) { put(a, &v, 4); }
static float gf(const void *a) { float v; memcpy(&v, a, 4); return v; }
static uint32_t g32(const void *a) { uint32_t v; memcpy(&v, a, 4); return v; }
static int third = 1;
static uint8_t *aims(void) { return view + (third ? 0x2E70 : 0x2CA0); }
static void look(float heading, float pitch) {
    pf(aims(), heading); pf(aims() + 4, pitch); pf(aims() + 0x48, heading); pf(view + 0x30, -sinf(heading)); pf(view + 0x34, cosf(heading));
    p64(view, g_base + (third ? GY_VT_TP : GY_VT_FP)); pf(aims() - 0x20, -1.2f); pf(aims() - 0x1C, 1.1f);
}
static void fresh(void) {      /* a player on foot who aims, the stick in the middle, nothing else */
    memset(pads, 0, sizeof pads); PADDATA[0x4C] = 1; p32(PADDATA, 0x100); memset(PADDATA + 4, 128, 4);
    p64(at(GY_DIRECTOR), (uint64_t)(uintptr_t)director); p64(director + 0x230, (uint64_t)(uintptr_t)view); director[0x300] = 1;
    p64(at(RADIO_OBJECT), (uint64_t)(uintptr_t)radio); p64(radio + 0xF98, 0); p32(at(FC_S), 0); p32(at(UI_TIME_FLAGS), 0); pf(at(FC_GCAM + 0x50), 60);
    third = 1; look(0, 0); us = 25000;
    memset(at(SA_BOX), 0, sizeof(struct sa_box)); BOX.set = (struct sa_set){ 1, 180 * DEG, 0.08f, 0.4f, 0.07f, 0, 180 * DEG, 1e4f, 0, 5, 0, 0, 0, 0 }; memset(at(0xE800900), 0, 0x100);
    BOX.then = clock_;
}
static float h, p;             /* how far the camera turned */
static int frame(int x, int y) {   /* 1 = the stick was taken */
    float was[2] = { gf(aims()), gf(aims() + 4) }; uint8_t pad[0xA0]; uint32_t taken = BOX.turned, cmp = (uint32_t)(clock_ / 25000 & 1);
    PADDATA[6] = (uint8_t)(128 + x); PADDATA[7] = (uint8_t)(128 + y); p64(PADDATA + 0x50, clock_ += us); memcpy(pad, PADDATA, sizeof pad);
    p32(at(PAD0 + 0x5B0), cmp);
    g_bx = g_base + PAD0; g_bp = (uint64_t)(uintptr_t)PADDATA + 0xA0; g_way = g_base + 0xE800000; g_ax = 0;
    run_site();
    assert(!g_ax && g_bx == g_base + PAD0 && g_bp == (uint64_t)(uintptr_t)PADDATA + 0xA0 && g_zero == !cmp);   /* as the game left them, and its compare */
    h = gf(aims()) - was[0]; p = gf(aims() + 4) - was[1];
    taken = BOX.turned - taken;
    if (taken && BOX.set.hint > 0) { pad[6] = PADDATA[6]; pad[7] = PADDATA[7]; }   /* hints() looks at them */
    else if (taken) pad[6] = pad[7] = 128;
    assert(!memcmp(PADDATA, pad, sizeof pad));                          /* the two bytes of the right stick, nothing else */
    return (int)taken;
}
static int near_(float a, float b) { return fabsf(a - b) < 2e-6f; }
static void rule(int x, int y, float *right, float *up) {               /* the same in C */
    const struct sa_set *s = &BOX.set;
    float len = sqrtf((float)(x * x + y * y)) / 127, t = fminf((len - s->dead) / (1 - s->dead), 1), ax = (float)abs(x), ay = (float)abs(y);
    *right = *up = 0;
    if (!(len - s->dead > 0)) return;
    float v = s->full * t * (s->share + (1 - s->share) * t * t) * (float)us * 1e-6f;
    float wx = ax >= ay ? ax : fmaxf((ax - s->cross * ay) / (1 - s->cross), 0), wy = ay >= ax ? ay : fmaxf((ay - s->cross * ax) / (1 - s->cross), 0);
    float w = sqrtf(wx * wx + wy * wy);
    *right = copysignf(v * wx / w, (float)x); *up = copysignf(v * s->full_up / s->full * wy / w, (float)-y);
}
static void nothing(const char *why) { int t = frame(90, -70); if (t || h || p) { printf("did something: %s\n", why); assert(0); } }

static void turns(void) {
    for (int t3 = 0; t3 < 2; t3++) for (int x = -128; x < 128; x += 5) for (int y = -128; y < 128; y += 3) {
        float r, u; fresh(); third = t3; look(0.3f, 0.05f);
        assert(frame(x, y)); rule(x, y, &r, &u); assert(near_(h, -r) && near_(p, u));
    }
    fresh(); assert(frame(127, 0)); float side = -h; fresh(); assert(frame(0, -127)); assert(near_(side, 180 * DEG / 40) && near_(p, side) && !h);   /* equal axes, the rim */
    fresh(); assert(frame(7, 7) && !h && !p); fresh(); assert(frame(0, 11) && p < 0 && p > -0.02f * DEG);   /* out of the dead zone it starts from 0 */
    /* straight up with the thumb a little off: nothing to the side. Diagonals stay, and nothing jumps in between */
    for (int x = -8; x <= 8; x++) { fresh(); assert(frame(x, -125) && !h && p > 0); fresh(); assert(frame(125, x) && !p && h < 0); }
    fresh(); frame(80, -80); assert(near_(-h, p)); fresh(); frame(-80, 80); assert(near_(h, -p));
    float was = 0; for (int x = 0; x <= 125; x++) { fresh(); frame(x, -125); assert(-h >= was - 1e-6f && -h - was < 0.1f * DEG); was = -h; }
    fresh(); BOX.set.cross = 0; frame(8, -125); assert(h < 0);
    /* no memory: the same frame again turns the same, and with the stick back in the middle nothing turns in that very frame */
    fresh(); frame(127, -100); float h1 = h, p1 = p; for (int i = 0; i < 8; i++) { look(0, 0); frame(127, -100); assert(near_(h, h1) && near_(p, p1)); }
    look(0, 0); frame(0, 0); assert(!h && !p); frame(6, -5); assert(!h && !p); frame(-127, 100); assert(near_(h, -h1) && near_(p, -p1));
    /* time, zoom, the game's inverted look */
    fresh(); us = 16667; frame(127, 0); assert(near_(h, -180 * DEG * 0.016667f)); fresh(); us = 500000; frame(127, 0); assert(near_(h, -180 * DEG * 0.025f));
    fresh(); pf(at(FC_GCAM + 0x50), 10); frame(127, 0); assert(near_(h, -180 * DEG / 40 / 5)); fresh(); pf(at(FC_GCAM + 0x50), NAN); frame(127, 0); assert(near_(h, -180 * DEG / 40));
    for (uint32_t i = 0; i < 4; i++) { fresh(); BOX.set.invert = i; frame(100, -100); assert((h > 0) == (i >> 1) && (p < 0) == (i & 1)); }
    /* once around, the limits */
    fresh(); look(-3.14f, 0); frame(127, 0); assert(gf(aims()) > 3); fresh(); look(3.14f, 0); frame(-127, 0); assert(gf(aims()) < -3);
    fresh(); look(0, 1.09f); frame(0, -127); assert(gf(aims() + 4) == 1.1f); fresh(); look(0, -1.19f); frame(0, 127); assert(gf(aims() + 4) == -1.2f);
    fresh(); look(0, 1.39f); pf(aims() - 0x1C, 9); frame(0, -127); assert(gf(aims() + 4) == 1.4f);
    /* what the game adds to the heading in between stays, ours comes on top */
    fresh(); frame(50, 0); float ours = h, then = gf(aims()); pf(aims(), then + 0.01f); frame(50, 0); assert(near_(gf(aims()), then + 0.01f + ours));
}
static void eased(void) {
    /* smoothing: a tenth of a second = 4 frames to the whole speed in equal steps; a stop, L2 or the weapon down begins it again */
    const float whole = 180 * DEG / 40;
    fresh(); BOX.set.ease = 10;
    for (int i = 1; i < 8; i++) { look(0, 0); frame(127, 0); assert(near_(-h, whole * fminf((float)i / 4, 1))); }
    look(0, 0); frame(0, 0); assert(!h && !BOX.eased); frame(-127, 0); assert(near_(h, whole / 4));
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 6; i++) { look(0, 0); frame(127, 0); } assert(near_(-h, whole));
        if (k) director[0x300] = 0; else p32(PADDATA, 0);
        nothing("not aiming"); director[0x300] = 1; p32(PADDATA, 0x100); look(0, 0); frame(127, 0); assert(near_(-h, whole / 4));
    }
    /* boost: only at the rim, whole after its time, gone in the frame the stick leaves the rim */
    fresh(); BOX.set.boost_up = 0.5f; BOX.set.rise = 10;
    for (int i = 1; i < 8; i++) { look(0, 0); frame(0, -127); assert(near_(p, whole * (1 + 0.5f * fminf((float)i / 4, 1)))); }
    look(0, 0); frame(127, 0); assert(near_(-h, whole)); BOX.set.boost = 1; look(0, 0); frame(127, 0); assert(near_(-h, 2 * whole));
    float r, u; look(0, 0); frame(0, -110); rule(0, -110, &r, &u); assert(near_(p, u) && !BOX.boosted);
    /* each axis its own speed */
    fresh(); BOX.set.full_up = 90 * DEG; frame(0, -127); assert(near_(p, whole / 2)); look(0, 0); frame(127, 0); assert(near_(-h, whole)); look(0, 0); frame(90, -90); assert(near_(-h, 2 * p));
}
static void tweaks(void) {
    const float whole = 1 * DEG;
    fresh(); BOX.set.tweak = whole; BOX.set.zone = 100; BOX.set.dead = 0.5f;      /* the camera itself turns from 63.5 on */
    frame(20, 0); assert(!h && !p);                                              /* the first frame: from wherever the stick is */
    frame(50, 0); assert(near_(h, -0.3f * whole) && !p); frame(50, 0); assert(near_(h, 0)); frame(0, -40); assert(near_(h, 0.5f * whole) && near_(p, 0.4f * whole));
    frame(0, 0); assert(near_(p, -0.4f * whole));                                /* back with the stick */
    look(0, 0);                                                                  /* a round trip from the middle to the middle */
    float sum = 0; static const int WAY[][2] = { { 10, 5 }, { 40, -30 }, { -20, 44 }, { 3, 60 }, { -55, 0 }, { 0, 0 } };
    for (size_t i = 0; i < sizeof WAY / sizeof *WAY; i++) { frame(WAY[i][0], WAY[i][1]); sum += fabsf(h) + fabsf(p); }
    assert(sum > whole && near_(gf(aims()), 0) && near_(gf(aims() + 4), 0));     /* all in all nothing */
    /* beyond the dead zone both add up, beyond the zone the tweak stays where it is */
    float r, u; look(0, 0); frame(90, 0); rule(90, 0, &r, &u); assert(near_(-h, r + 0.9f * whole)); look(0, 0); frame(110, 0); rule(110, 0, &r, &u); assert(near_(-h, r + 0.1f * whole));
    look(0, 0); frame(127, 0); rule(127, 0, &r, &u); assert(near_(-h, r));
    /* the whole stick: the turn is the one without a tweak and the tweak's own step, also where the shorter way is nearly 0 */
    for (int x = -127; x < 128; x++) for (int y = -127; y < 128; y++) {
        if (x * x + y * y <= 64 * 64) continue;
        float len = sqrtf((float)(x * x + y * y)), step = whole / (len > 100 ? len : 100);
        look(0, 0); frame(0, 0); look(0, 0); frame(x, y); rule(x, y, &r, &u);
        if (!(fabsf(-h - r - (float)x * step) < 1e-4f && fabsf(p - u + (float)y * step) < 1e-4f)) { printf("stick %d %d: %g %g, not %g %g\n", x, y, -h, p, r + (float)x * step, u - (float)y * step); abort(); }
    }
    /* let go of L2 and aim again: no jump, whatever the stick does in between */
    p32(PADDATA, 0); nothing("no L2"); p32(PADDATA, 0x100); look(0, 0); frame(50, 0); assert(!h);
    frame(0, 0); pf(at(FC_GCAM + 0x50), 25); frame(50, 0); assert(near_(h, -0.25f * whole));      /* zoomed in twice: half */
    fresh(); BOX.set.tweak = whole; BOX.set.zone = 100; BOX.set.dead = 0.5f; BOX.set.invert = 3; frame(0, 0); frame(50, -50); assert(h > 0 && p < 0);
}
static void hints(void) {          /* what of the stick the game still gets; our own turn is the same */
    for (int x = -127; x < 128; x += 7) for (int y = -127; y < 128; y += 7) {
        float len = sqrtf((float)(x * x + y * y)), r, u, k; if (fabsf(len - 0.08f * 127) < 0.5f) continue;
        fresh(); BOX.set.hint = 40; frame(x, y); k = len < 0.08f * 127 ? 0 : (len < 40 ? len : 40) / len; rule(x, y, &r, &u);
        assert(fabsf((float)PADDATA[6] - 128 - (float)x * k) < 0.51f && fabsf((float)PADDATA[7] - 128 - (float)y * k) < 0.51f && fabsf(-h - r) < 1e-4f && fabsf(p - u) < 1e-4f);
    }
}
static void train(void) {          /* the floor turns: the heading stays behind the picture, by any angle */
    float r, u; rule(60, 50, &r, &u);
    for (int t3 = 0; t3 < 2; t3++) for (int i = -31; i < 32; i++) {
        fresh(); third = t3; look(0.1f * (float)i, 0); pf(aims(), 0.4f); assert(frame(60, 50) && near_(-h, r) && near_(p, u) && !BOX.lost[0]);
        if (abs(i) > 2) { fresh(); third = t3; look(0, 0); pf(aims() + 0x48, 0.1f * (float)i); nothing("a camera that looks elsewhere"); assert(BOX.lost[0] == 1); }
    }
}
static void kept(void) {           /* the game takes our turn of the last frame back */
    float r, u, h0, p0; rule(60, 50, &r, &u);
    for (int t3 = 0; t3 < 2; t3++) for (int keep = 0; keep < 2; keep++) for (int way = -1; way < 2; way += 2) {
        fresh(); third = t3; look(0.3f, 0.05f); BOX.set.invert = keep ? 4 : 0; rule(60 * way, 50, &r, &u); h0 = gf(aims()); p0 = gf(aims() + 4);
        for (int i = 0; i < 10; i++) { frame(60 * way, 50); if (i < 9) look(h0, p0); }
        float n = keep ? 2 : 1; assert(fabsf(gf(aims()) - h0 + n * r) < 1e-5f && fabsf(gf(aims() + 4) - p0 - n * u) < 1e-5f && BOX.kept == (keep ? 9 : 0));
        fresh(); third = t3; look(0.3f, 0.05f); BOX.set.invert = 4; frame(60 * way, 50); look(h0 + 0.2f * (float)way, p0 - 0.2f); h0 = gf(aims()); frame(60 * way, 50); assert(fabsf(gf(aims()) - h0 + 2 * r) < 1e-5f);   /* pulled far back: one turn, no more */
        look(gf(aims()) - 0.1f * (float)way, 0.05f); h0 = gf(aims()); uint32_t k = BOX.kept; p0 = gf(aims() + 4); frame(60 * way, 50); assert(fabsf(gf(aims()) - h0 + r) < 1e-5f); (void)k;   /* pushed on: the game's */
        fresh(); third = t3; look(0.3f, 0.05f); BOX.set.invert = 4; frame(60 * way, 50); look(0.3f, 0.05f); frame(0, 0); assert(!h && !p && !BOX.kept);               /* the stick let go: the game's */
        look(0.3f, 0.05f); frame(60 * way, 50); assert(!BOX.kept && near_(-h, r));
        pf(aims() + 0x60, 0.01f); look(0.3f, 0.05f); frame(60 * way, 50); assert(!BOX.kept && near_(-h, r)); look(0.3f, 0.05f); frame(60 * way, 50); assert(BOX.kept == 1); pf(aims() + 0x60, 0);   /* recoil that moves, and that stands */
    }
    fresh(); BOX.set.invert = 4; look(0, 0); for (int i = 0; i < 20; i++) { frame(100, -70); rule(100, -70, &r, &u); assert(near_(-h, r) && near_(p, u)); look(gf(aims()), gf(aims() + 4)); } assert(!BOX.kept);   /* nothing taken: nothing changes */
}
static void stays_out(void) {
    fresh(); BOX.set.on = 0; nothing("off"); fresh(); BOX.set.on = 2; nothing("only watching"); assert(BOX.kind == 3);
    fresh(); p32(PADDATA, 0); nothing("no L2");
    fresh(); p32(at(FC_S), 1); nothing("Freecam");
    fresh(); at(UI_TIME_FLAGS)[0] = 4; nothing("a wheel"); fresh(); at(UI_TIME_FLAGS)[1] = 1; nothing("paused"); fresh(); at(UI_TIME_FLAGS)[0] = 1; assert(frame(90, 0) && h);
    static const uint8_t DOWN[] = { 0, 3, 0xFF, 2 };
    for (size_t i = 0; i < sizeof DOWN; i++) { fresh(); director[0x300] = DOWN[i]; nothing("weapon down"); }
    fresh(); p64(radio + 0xF98, 1); nothing("vehicle"); assert(BOX.rode == 1 && !BOX.turned); director[0x300] = 0xFF; nothing("brake"); assert(BOX.braked == 1);
    p32(PADDATA, 0); nothing("vehicle without L2"); assert(BOX.rode == 1 && BOX.braked == 1 && !BOX.kind);
    fresh(); p64(at(RADIO_OBJECT), 0); assert(frame(90, 0) && h);
    fresh(); PADDATA[0x4C] = 0; nothing("no controller");
    fresh(); p64(view, g_base + 0x1000); nothing("another camera"); assert(BOX.lost[0] == 1 && BOX.strange == g_base + 0x1000);
    fresh(); p64(view, g_base + 0x1000); p32(PADDATA, 0); nothing("another camera, no L2"); assert(!BOX.lost[0] && !BOX.lost[1] && !BOX.strange && BOX.then == clock_);
    fresh(); p64(at(GY_DIRECTOR), 0); nothing("no director"); fresh(); p64(at(GY_DIRECTOR), (uint64_t)(uintptr_t)director + 1); nothing("odd director");
    fresh(); p64(director + 0x230, 0); nothing("no camera"); fresh(); p64(director + 0x230, (uint64_t)(uintptr_t)view + 8); nothing("odd camera");
    fresh(); pf(aims() + 0x48, 0.3f); nothing("heading elsewhere"); fresh(); pf(view + 0x30, NAN); nothing("no direction"); fresh(); pf(aims() + 0x48, 6.2f); assert(frame(90, 0));   /* once around: the same */
}
static void gyro_too(void) {   /* Gyro Aim alone, and both */
    for (int both = 0; both < 2; both++) {
        fresh(); BOX.set.on = (uint32_t)both; const float turn[3] = { 0, 0.5f, 0 }, up[3] = { 0, 1, 0 };
        p32(at(0xE800920), 1); pf(at(0xE800924), 1); pf(at(0xE800928), 1); p64(at(0xE800998), clock_);
        put(PADDATA + 0x1C, up, 12); put(PADDATA + 0x28, turn, 12);
        for (int i = 0; i < 40; i++) { look(0, 0); assert(frame(0, 0) == both); }       /* until it knows where down is */
        float gyro = h; assert(gyro > 0.01f && gyro < 0.02f);
        look(0, 0); assert(frame(127, 0) == both && near_(h, gyro - (both ? 180 * DEG / 40 : 0)));
    }
    fresh(); p32(at(0xE8009BC), 1); p32(at(0xE8009C0), 1); assert(frame(127, 0) && h);   /* Gyro's own third and first person rows do not count here */
}
static void drift(int x, int y, int n) {       /* something else turns 0.01 sideways and 0.002 down before each frame */
    for (int i = 0; i < n; i++) {
        float a = gf(aims()) + 0.01f; pf(aims(), a); pf(aims() + 0x48, a); pf(aims() + 4, gf(aims() + 4) - 0.002f); pf(view + 0x30, -sinf(a)); pf(view + 0x34, cosf(a));
        frame(x, y);
    }
}
static void counts(void) {
    for (uint32_t on = 1; on < 3; on++) {
        fresh(); BOX.set.on = on;
        drift(0, 0, 6); drift(3, -120, 6); drift(60, -60, 6); p64(radio + 0xF98, 1); drift(0, 0, 6); drift(50, 0, 2); p64(radio + 0xF98, 0); p32(PADDATA, 0); drift(3, 120, 6); drift(60, 0, 3);
        static const uint32_t N[5] = { 6, 6, 6, 6, 6 };                 /* each counts for the frame before it */
        for (int k = 0; k < 5; k++) {
            const struct sa_rest *o = &BOX.others[k];
            assert(o->n == N[k] && fabsf(o->heading / (float)o->n - 0.01f) < 1e-5f && fabsf(o->pitch / (float)o->n - 0.002f) < 1e-5f);
        }
    }
    fresh(); frame(0, 0); director[0x300] = 0; frame(0, 0); look(1, 0); director[0x300] = 1; frame(0, 0); assert(!BOX.others[0].n);   /* not over a time without aim */
    fresh(); frame(60, 0); look(gf(aims()), 0); frame(0, 0); frame(0, 0); assert(BOX.others[2].n == 1 && BOX.others[2].heading < 1e-6f && BOX.others[0].n == 1 && !BOX.others[0].heading);
}
#ifdef ST_SITE
NAMED(uint64_t, g_look);
__asm__(".text\n.globl run_sights\nrun_sights:\npush %r14; mov g_look(%rip),%r14; call *g_way(%rip); pop %r14; ret\n");
void run_sights(void) __asm__("run_sights");
static int freed(uint8_t *look_at) {   /* one frame of the look code: is the limit away */
    pf(look_at + 0x1BF0, -1.5f); pf(look_at + 0x1BF4, 1.5f); g_look = (uint64_t)(uintptr_t)look_at; g_way = g_base + 0xE827200; run_sights();
    assert((gf(look_at + 0x1BF0) < -3.14f) == (gf(look_at + 0x1BF4) > 3.14f) && fabsf(gf(look_at + 0x1BF4)) < 3.1416f); return gf(look_at + 0x1BF4) > 3;
}
static void limits(void) {
    line(&gST[0], gST[0].new_); *at(ST_SITE + 9) = 0xC3;
    int32_t to; uint8_t jump[9]; for (int i = 0; i < 9; i++) { unsigned v; assert(sscanf(gST[1].new_ + 2 * i, "%2x", &v) == 1); jump[i] = (uint8_t)v; }
    memcpy(&to, jump + 1, 4); assert(jump[0] == 0xE9 && gST[1].rva == ST_SITE && gST[1].n == 9 && ST_SITE + 5 + (uint32_t)to == gST[0].rva);
    for (int stick = 0; stick < 128; stick += 60) { fresh(); third = 0; look(0, 0); frame(stick, 0); assert(freed(view + 0x1080) && BOX.freed == 1 && !freed(view + 0x1250)); }
    BOX.set.on = 2; assert(!freed(view + 0x1080)); BOX.set.on = 0; assert(!freed(view + 0x1080));
    fresh(); third = 0; look(0, 0); p32(PADDATA, 0); frame(0, -90); assert(BOX.kind == 5 && !freed(view + 0x1080));       /* without L2 */
    fresh(); third = 0; look(0, 0); p64(radio + 0xF98, 1); frame(0, 0); assert(BOX.kind == 4 && !freed(view + 0x1080));    /* in a vehicle */
    fresh(); look(0, 0); frame(60, 0); assert(!freed(view + 0x1250) && !BOX.freed);                                        /* third person has none */
}
NAMED(uint64_t, g_part); NAMED(uint64_t, g_effect); NAMED(uint64_t, g_asked);
__asm__(".text\n.globl run_effect\nrun_effect:\npush %rbx; push %r14; sub $8,%rsp; mov g_part(%rip),%rbx; mov g_effect(%rip),%r14; call *g_way(%rip)\n"
        "mov %rax,g_asked(%rip); add $8,%rsp; pop %r14; pop %rbx; ret\n");
void run_effect(void) __asm__("run_effect");
static int goes(uint8_t *part) {   /* the game gets to an effect on this part of a camera: is it taken off (1) or asked (0) */
    static uint64_t effect = 77; uint32_t was = BOX.let_go; g_part = (uint64_t)(uintptr_t)part; g_effect = (uint64_t)(uintptr_t)&effect; g_way = g_base + 0xE827280; part[0x220] = 3; p64(part + 0x80, 0); run_effect();
    assert(part[0x220] == (g_asked == 1 ? 2 : 3)); { uint64_t off; memcpy(&off, part + 0x80, 8); assert(off == (g_asked == 1 ? g_effect : 0)); }
    assert(g_asked == 77 || g_asked == 1); assert(BOX.let_go == was + (g_asked == 1)); return g_asked == 1;
}
static void held(void) {
    line(&gST[2], gST[2].new_); *at(AH_SITE + 6) = 0xC3; memcpy(at(AH_SITE + 0x19), "\xB8\x01\x00\x00\x00\xC3", 6);
    memcpy(at(AH_OFF), "\x48\x89\x77\x10\xC3", 5);   /* the game's: here it notes which effect, in the part it was given */
    int32_t to; uint8_t jump[6]; for (int i = 0; i < 6; i++) { unsigned v; assert(sscanf(gST[3].new_ + 2 * i, "%2x", &v) == 1); jump[i] = (uint8_t)v; }
    memcpy(&to, jump + 1, 4); assert(jump[0] == 0xE9 && gST[3].rva == AH_SITE && gST[3].n == 6 && AH_SITE + 5 + (uint32_t)to == gST[2].rva);
    uint8_t *part = view + 0x33B0;
    #define AIMED(x, y) fresh(); third = 0; look(0, 0); BOX.set.invert = 4; frame(x, y)
    AIMED(60, 0); assert(BOX.kind == 3 && goes(part) && !goes(part + 0x10) && !goes(view + 0x1080)); AIMED(0, 90); assert(BOX.kind == 2 && goes(part));
    BOX.set.invert = 0; assert(!goes(part)); BOX.set.invert = 4; BOX.set.on = 2; assert(!goes(part)); BOX.set.on = 0; assert(!goes(part));
    AIMED(0, 0); assert(BOX.kind == 1 && !goes(part));                                       /* the stick let go: the game's own */
    fresh(); third = 0; look(0, 0); BOX.set.invert = 4; p32(PADDATA, 0); frame(0, -90); assert(BOX.kind == 5 && !goes(part));      /* without L2 */
    fresh(); third = 0; look(0, 0); BOX.set.invert = 4; p64(radio + 0xF98, 1); frame(60, 0); assert(BOX.kind != 2 && BOX.kind != 3 && !goes(part));   /* in a vehicle */
    #undef AIMED
}
#else
static void limits(void) { }
static void held(void) { }
#endif
static void payload(void) {
    const int stick = cfg_index("Better aim"), gyro = cfg_index("Gyro aim");
    fresh(); memset(at(SA_BOX), 0, sizeof(struct sa_box)); line(&gGY[SITE], gGY[SITE].orig);
    for (int i = 0; i < SA_ROWS; i++) p32(at(SA_IS[i].title), joaat_l(SA_IS[i].key));
    uint8_t *v = at(SA_VALUES);
    sa_new_game(); sa_tick(); assert(!sites && !BOX.set.on && !access("stickaim.txt", F_OK));          /* off: only the rows' numbers */
    static const int USUAL[SA_ROWS] = { 20, 20, 50, 20, 20, 5, 1, 5, 2, 0, 60, 10 };
    for (int i = 0; i < SA_ROWS; i++) assert((int)g32(v + 4 * i) == USUAL[i]);
    assert(!sa_set(1) && g_on[stick] == 1); inverted = 1; sa_tick();
    assert(sites == 1 && at(gGY[SITE].rva)[0] == 0xE9 && BOX.set.on == 1 && near_(BOX.set.full, 50 * DEG) && near_(BOX.set.full_up, 50 * DEG) && near_(BOX.set.dead, 0.05f) &&
           near_(BOX.set.share, 0.25f) && near_(BOX.set.cross, 0.07f) && near_(BOX.set.ease, 20) && near_(BOX.set.boost, 2.5f) && near_(BOX.set.boost_up, 1) && near_(BOX.set.rise, 5) && BOX.set.invert == 5 && verdict == CHECK_WAITS);
    inverted = -1; sa_tick(); assert(BOX.set.invert == 5 && sites == 1);       /* not readable for a moment */
    frame(127, 0); assert(h); sa_tick(); assert(verdict == CHECK_OK);
    p32(v, 30); sa_tick(); assert(near_(BOX.set.full, 75 * DEG) && near_(BOX.set.full_up, 50 * DEG) && strstr(all_logs, "ADS Look Horizontal Speed row: 30"));
    assert(!g32(v + 4 * SA_PRESET));                                          /* no longer one of the presets */
    p32(v + 4 * SA_DAMP, 0); p32(v + 4 * SA_CURVE, 0); sa_tick(); assert(BOX.set.ease > 9999 && near_(BOX.set.share, 1));   /* 0 is a setting here */
    p32(v + 4 * SA_BOOST_X, 500); sa_tick(); assert(near_(BOX.set.boost, 100 / 30.f) && near_(BOX.set.boost_up, 1) && g32(v + 4 * SA_BOOST_X) == 100);
    memset(v, 0, 4 * SA_ROWS); sa_tick(); assert(g32(v) == 30 && g32(v + 4 * SA_BOOST_X) == 100 && !g32(v + 4 * SA_DAMP));   /* empty rows: filled again, not read */
    for (uint32_t k = 3; k; k--) {                                            /* a preset sets every row, and is known again by its numbers */
        p32(v + 4 * SA_PRESET, k); sa_tick(); for (int i = 0; i < SA_PRESET; i++) assert((int)g32(v + 4 * i) == SA_SETS[k - 1][i]);
        assert(g32(v + 4 * SA_PRESET) == k && near_(BOX.set.full, (float)SA_SETS[k - 1][0] * 2.5f * DEG)); sa_tick(); assert(g32(v + 4 * SA_PRESET) == k);
    }
    assert(!BOX.set.tweak); p32(v + 4 * SA_TWEAK, 1); sa_tick(); assert(near_(BOX.set.tweak, 1 * DEG) && fabsf(BOX.set.zone - 127 * 0.62f) < 0.02f && g32(v + 4 * SA_PRESET) == 1);
    assert(!BOX.set.hint); g_sa[SA_HINT] = 30; sa_tick(); assert(near_(BOX.set.hint, 1.27f * 30)); g_sa[SA_HINT] = 0;
    p32(v + 4 * SA_ZONE, 0); p32(v + 4 * SA_OFFSET, 25); sa_tick(); assert(near_(BOX.set.tweak, 2.5f * DEG) && fabsf(BOX.set.zone - 127 * 0.05f) < 0.02f); p32(v + 4 * SA_TWEAK, 0); sa_tick(); assert(!BOX.set.tweak);
    for (int i = 0; i < SA_PRESET; i++) p32(v + 4 * i, (uint32_t)SA_SETS[1][i]);
    sa_tick(); assert(g32(v + 4 * SA_PRESET) == 2);
    FILE *f = fopen("stickaim.txt", "w"); fprintf(f, "# x\nspeed_x=5\ndeadzone=33\nads_look_horizontal_speed = 25\nright_stick_deadzone=99\nlook_input_curve=40\nstraight=0\nwatch=1\n"); fclose(f); g_sa_file = 0;
    sa_tick(); assert(near_(BOX.set.dead, 0.5f) && near_(BOX.set.share, 0.25f) && !BOX.set.cross && BOX.set.on == 2 && g_sa[SA_SPEED_X] == 25 && g32(v) == 25 && !g32(v + 4 * SA_PRESET));
    all_logs[0] = 0; for (int i = 0; i < 31; i++) { frame(0, 0); sa_tick(); } assert(strstr(all_logs, "only watching, aiming, stick in the middle: 0.0000 sideways"));
    g_sa[SA_WATCH] = 0; g_on[gyro] = 1; sa_set(0); sa_tick(); assert(!BOX.set.on && sites == 1); nothing("switched off");         /* Gyro Aim keeps the code */
    sa_set(1); sa_tick(); g_on[gyro] = 0; sa_set(0); sa_tick(); assert(sites == 2 && at(gGY[SITE].rva)[0] != 0xE9 && !BOX.set.on);
    sa_tick(); assert(sites == 2 && !sights);
    if (IS_HERE(gST)) { sa_set(1); sa_tick(); assert(sights == 1); sa_set(0); sa_tick(); assert(!sights); st_odd = 1; sa_new_game(); sa_set(1); sa_tick(); assert(BOX.set.on == 1 && g_st_failed); sa_set(0); sa_tick(); st_odd = 0; sites = 2; }
    live_write(gGY + 1, SITE, 1); BOX.set.on = 1; sa_new_game(); sa_tick(); assert(!BOX.set.on && sites == 4);      /* left on by an earlier run */
    odd = 1; sa_new_game(); sa_set(1); sa_tick(); sa_tick(); assert(notes == 1 && !BOX.set.on && sa_set(1) == -1 && !sa_set(0));
    remove("stickaim.txt");
}
int main(void) {
    char dir[] = "/tmp/stick-aim-XXXXXX"; assert(mkdtemp(dir) && !chdir(dir));
    void *world = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON, -1, 0); assert(world != MAP_FAILED); g_base = (uint64_t)(uintptr_t)world;
    uint8_t *objects = mmap(NULL, 0x10000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); assert(objects != MAP_FAILED);
    director = objects; view = objects + 0x4000; radio = objects + 0x8000;
    for (int i = 0; i <= SITE; i++) line(&gGY[i], gGY[i].new_);
    int32_t to; memcpy(&to, at(gGY[SITE].rva + 1), 4); assert(gGY[SITE].rva + 5 + (uint32_t)to == 0xE800000);
    *at(OL_BACK) = 0xC3;
    turns(); eased(); tweaks(); hints(); train(); kept(); stays_out(); gyro_too(); counts(); limits(); held(); payload();
    assert(!chdir("/") && !rmdir(dir));
    puts("Better Aim: curve, axes, dead zones, smoothing, boost, tweak zone, turns taken back, nothing holds the view, a train that turns, the limit of the sights, the cases it stays out of, Gyro Aim beside it, rows and file");
    return 0;
}
