/* needs: gPF */
/* Photo Studio free camera: the real site and cave (the bytes in game/<version>/) on a model of the photo camera's update. x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#include "data_log.h"
#pragma GCC diagnostic pop
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif
#define BOX 0xE828400u
#define SECTOR 512.0f                                        /* the model's: the game keeps its own number in memory */
struct place { float x, y, z; int16_t sx, sy; };
static uint8_t *game, cam[0x8000], photo[0x500];
static void (*update)(void *);
static uint32_t frame = 1000;
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); game[l->rva + i] = (uint8_t)v; } }
#define F(p, off) (*(float *)(void *)((p) + (off)))
#define U(p, off) (*(uint32_t *)(void *)((p) + (off)))
#define P(off) (*(struct place *)(void *)(cam + (off)))
static double X(struct place p) { return p.x + (double)p.sx * SECTOR; }
static double Y(struct place p) { return p.y + (double)p.sy * SECTOR; }
static double gap(struct place a, struct place b) { return sqrt(pow(X(a) - X(b), 2) + pow(Y(a) - Y(b), 2) + pow(a.z - b.z, 2)); }
static double wall = 1e9;                                    /* nothing gets past this x */
/* One frame: what the site gives, then the game's own walk from the last place to it. */
static struct place tick(void) {
    U(game, FRAME_COUNT) = ++frame;
    for (int i = 0; i < 8; i++) F(cam, 0x6EE8 + 4 * i) = (float)i + 0.5f;
    update(cam);
    for (int i = 0; i < 8; i++) assert(F(cam, 0x7020 + 4 * i) == (float)i + 0.5f);   /* ymm0 is still the game's */
    struct place to = P(0x7000);
    if (memcmp(cam + 0x6F30, game + PF_NOWHERE, 16) && X(to) > wall) to.x -= (float)(X(to) - wall);
    P(0x50) = P(0x6F30) = to;
    return to;
}
static void held(uint32_t b) { U(game, PAD0 + 0x30) = b; }
static void tap(uint32_t b) { held(b); tick(); tick(); held(0); tick(); }
static void stick(float lx, float ly, float l2, float r2) { F(game, PAD0 + 0x38) = lx; F(game, PAD0 + 0x3C) = ly; F(game, PAD0 + 0x48) = l2; F(game, PAD0 + 0x4C) = r2; }
static uint32_t is_free(void) { return U(game, BOX); }

/* asm/photo_scene.asm: flags, whether the camera moves, and the scripts' wish, as the game goes on with them */
struct asked { uint32_t flags, moves, still; };
static struct asked opened(uint32_t flags, uint32_t moves, uint32_t still, uint32_t state) {
    struct asked a; U(photo, 0x424) = flags;
    uint64_t at = (uint64_t)(uintptr_t)(game + PS_SITE), si = at;
    register uint64_t r8 __asm__("r8") = state; register uint64_t r9 __asm__("r9") = (uint64_t)(uintptr_t)photo;
    __asm__ volatile("subq $128, %%rsp\n pushq %%rbx\n pushq %%r14\n movq %%r9, %%rbx\n movq %%r8, %%r14\n callq *%%rsi\n popq %%r14\n popq %%rbx\n addq $128, %%rsp"
                     : "=c"(a.flags), "+d"(moves), "+a"(still), "+S"(si) : "r"(r8), "r"(r9) : "memory", "cc");
    a.moves = moves; a.still = still; return a;
}
static void scenes(void) {
    void *some = photo; uint8_t none[8] = { 0 }; static uint8_t dir[0x918]; void *d = dir;
    line(&gPF[2], gPF[2].new_); line(&gPF[3], gPF[3].new_); game[PS_SITE + 7] = 0xC3;
    #define SAME(f, m, s, st) do { struct asked a = opened(f, m, s, st); assert(a.flags == ((f) & 0xFFFF) && a.moves == (m) && a.still == (s)); } while (0)
    SAME(0x45, 0, 1, 0x12C);                                                            /* no player, no camera of his */
    memcpy(game + PA_WHO_ELSE, &some, 8); SAME(0x45, 0, 0, 0x12C); memcpy(game + PS_DIRECTOR, &d, 8); SAME(0x45, 0, 0, 0x12C);
    memcpy(dir + 0x910, &some, 8);
    SAME(0x11, 0, 0, 0x12C); SAME(0x11, 0x400, 0, 0x12C); SAME(0x811, 0, 1, 0x12C);     /* his own camera: as the game has it */
    SAME(0x25, 0x400, 0, 0x12C); SAME(0x45, 0, 0, 0x10C);                               /* one that moves already; Photo Studio not up */
    for (uint32_t kind = 0; kind < 16; kind += 2) { struct asked a = opened(0x10905 | (kind << 4), 0, kind, 0x12C); assert(a.flags == 0x915 && a.moves == 0x400 && !a.still); }
    memcpy(game + PA_WHO_ELSE, none, 8); SAME(0x85, 0, 0, 0x12C);
}

int main(void) {
    game = mmap(0, 0xF000000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); assert(game != MAP_FAILED);
    /* rbx = the camera, ymm0 as the game has it there, the site, then both are put away */
    memcpy(game + PF_SITE - 12, "\x53\x48\x89\xfb\xc5\xfc\x10\x83\xe8\x6e\x00\x00", 12);
    memcpy(game + PF_SITE + 8, "\xc5\xfc\x11\x83\x20\x70\x00\x00\xc5\xfa\x7f\xab\x00\x70\x00\x00\xc5\xf8\x77\x5b\xc3", 21);
    void *at = game + PF_SITE - 12; memcpy(&update, &at, 8);
    memcpy(game + PF_SPREAD, "\x80\x80\x0c\x0d\x80\x80\x0e\x0f\x80\x80\x80\x80\x80\x80\x80\x80", 16);
    F(game, PF_SECTORS) = F(game, PF_SECTORS + 4) = F(game, PF_SECTOR) = SECTOR;
    for (int i = 0; i < 4; i++) F(game, PF_NOWHERE + 4 * (uint32_t)i) = 3e38f;
    void *p = photo, *c = cam; memcpy(game + PF_DIRECTOR, &p, 8); memcpy(photo + 0x2C0, &c, 8);
    U(game, FRAME_US) = 20000;
    F(cam, 0x20) = 0.6f; F(cam, 0x24) = 0.8f;                 /* right, forward (a little down) */
    F(cam, 0x30) = -0.64f; F(cam, 0x34) = 0.48f; F(cam, 0x38) = -0.6f;
    for (int i = 0; i < 8; i++) F(photo, 0x380 + 4 * i) = 0.1f * (float)(i + 1);
    F(photo, 0x39C) = 0.5f;                                  /* Speed 50 %: 5 m/s, 0.1 m in a frame */
    struct place orbit = { 500, -500, 30, 3, -2 }, now, was;
    P(0x3B30) = orbit; memcpy(cam + 0x6F30, game + PF_NOWHERE, 16);

    /* off: the game's own bytes, and ours without R3: always the place on the orbit, nothing else changed */
    for (int on = 0; on < 2; on++) {
        line(&gPF[0], gPF[0].new_); line(&gPF[1], on ? gPF[1].new_ : gPF[1].orig);
        stick(1, -1, 0, 1); cam[0x6D5C] = 1;
        for (int i = 0; i < 50; i++) { now = tick(); assert(!memcmp(&now, &orbit, 16) && cam[0x6D5C] == 1 && F(photo, 0x380) == 0.1f); }
        tap(0x8400); tap(0x4); tap(0x200); tap(0x80);         /* Freecam's own press, a tab, Reset Camera, Triangle */
        now = tick(); assert(!is_free() && !memcmp(&now, &orbit, 16));
    }
    /* R3 while the sticks move a light, and R3 that hands the sticks to a light or back */
    U(photo, 0x420) = 1; tap(0x400); assert(!is_free());
    held(0x400); tick(); U(photo, 0x420) = 0; tick(); held(0); tick(); assert(!is_free());
    held(0x400); tick(); U(photo, 0x420) = 1; tick(); held(0); tick(); assert(!is_free()); U(photo, 0x420) = 0;

    /* R3: free, and the view does not jump */
    stick(0, 0, 0, 0); was = tick(); tap(0x400); assert(is_free() == 1); now = tick(); assert(gap(was, now) < 1e-3);
    P(0x3B30).x += 3; now = tick(); assert(gap(was, now) < 1e-3);                            /* he looks round: the orbit goes, the camera stays */
    /* forward, sideways, up and down, by the camera's own axes and Photo Studio's Speed */
    stick(0, -1, 0, 0); was = now; now = tick(); assert(fabs(X(now) - X(was) + 0.064) < 1e-3 && fabs(Y(now) - Y(was) - 0.048) < 1e-3 && fabs(now.z - was.z + 0.06f) < 1e-3);
    stick(1, 0, 0, 0); was = now; now = tick(); assert(fabs(X(now) - X(was) - 0.06) < 1e-3 && fabs(Y(now) - Y(was) - 0.08) < 1e-3 && fabsf(now.z - was.z) < 1e-4f);
    stick(0, 0, 0, 1); was = now; now = tick(); assert(fabs(now.z - was.z - 0.1f) < 1e-3 && fabs(X(now) - X(was)) < 1e-4);
    stick(0, 0, 1, 0); was = now; now = tick(); assert(fabs(now.z - was.z + 0.1f) < 1e-3);
    U(photo, 0x420) = 1; was = now; now = tick(); assert(gap(was, now) < 1e-4); U(photo, 0x420) = 0;
    /* the sticks' sliders are held, every other one is the game's: 0x398 is Focus Distance */
    F(photo, 0x380) = F(photo, 0x384) = F(photo, 0x38C) = 0.9f; F(photo, 0x398) = 0.77f; F(photo, 0x390) = 0.66f; F(photo, 0x388) = 0.55f; tick();
    assert(F(photo, 0x380) == 0.1f && F(photo, 0x384) == 0.2f && F(photo, 0x38C) == 0.4f && F(photo, 0x398) == 0.77f && F(photo, 0x390) == 0.66f && F(photo, 0x388) == 0.55f);
    /* far past any limit, over the edges of many sectors, with x and y kept inside one */
    F(photo, 0x39C) = 1; stick(1, 0, 0, 0); was = now = tick();
    for (int i = 0; i < 20000; i++) { struct place last = now; now = tick(); assert(fabs(gap(last, now) - 0.2) < 2e-3 && fabsf(now.x) <= SECTOR && fabsf(now.y) <= SECTOR); }
    assert(gap(was, now) > 3900 && gap(was, now) < 4100);
    /* a wall: the game stops it there, and it gets away again */
    wall = X(now) + 0.5; for (int i = 0; i < 50; i++) now = tick();
    assert(X(now) <= wall + 1e-3); stick(-1, 0, 0, 0); was = now; now = tick(); assert(X(now) < X(was) - 0.1);
    /* R3: back, without one big jump and not held up by that wall; then the orbit alone counts */
    stick(1, -1, 0, 0); P(0x3B30).sx = (int16_t)(now.sx + 1); wall = X(now) - 1; orbit = P(0x3B30);
    double far = gap(now, orbit), step = 0; int n = 0; tap(0x400); assert(!is_free());
    for (now = tick(); memcmp(&now, &orbit, 16); n++) { was = now; now = tick(); if (gap(was, now) > step) step = gap(was, now); assert(n < 60); }
    assert(n >= 10 && step < far / 10); cam[0x6D5C] = 1; for (int i = 0; i < 5; i++) { now = P(0x7000); tick(); assert(!memcmp(cam + 0x7000, &orbit, 16) && cam[0x6D5C] == 1); }
    wall = 1e9;
    /* Reset Camera goes back too; a new visit to Photo Studio starts on the orbit, also with R3 down */
    tap(0x400); assert(is_free() == 1); tap(0x200); assert(!is_free()); for (int i = 0; i < 40; i++) now = tick();
    assert(!memcmp(&now, &orbit, 16)); tap(0x400); assert(is_free() == 1);
    frame += 500; held(0x400); now = tick(); held(0); tick(); assert(!is_free() && !memcmp(&now, &orbit, 16));
    /* a frame time that makes no sense counts as 1/60 s */
    tap(0x400); stick(0, 0, 0, 1); U(game, FRAME_US) = 0; was = tick(); now = tick(); assert(fabs(now.z - was.z - 0.1667f) < 2e-3);
    scenes();
    puts("Photo Studio free camera: ok");
    return 0;
}
