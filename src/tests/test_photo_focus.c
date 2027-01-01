/* needs: gPA */
/* Photo Studio autofocus: the real site and cave (the bytes in game/<version>/) where the photo camera's focus distance is set. x86-64 only. */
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
#define SECTOR 512.0f                                        /* the model's: the game keeps its own number in memory */
struct place { float x, y, z; int16_t sx, sy; };
static uint8_t *game, settings[0x1000], range[0x100], photo[0x500], cam[0x100], him[0x100];
static uint32_t frame = 1000;
static void (*put)(void *, void *, float, float);
#define F(p, off) (*(float *)(void *)((p) + (off)))
#define U(p, off) (*(uint32_t *)(void *)((p) + (off)))
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); game[l->rva + i] = (uint8_t)v; } }
/* One frame with the slider (0 to 1000) there: the focus distance the camera gets. */
static float at(int slider) {
    U(game, FRAME_COUNT) = ++frame;
    F(photo, 0x398) = (float)slider / 1000;
    float lo = F(range, 0x60), hi = F(range, 0x64);
    put(settings, range, 7.5f, lo + (hi - lo) * F(photo, 0x398));
    assert(F(settings, 0x4BC) == 7.5f);                      /* xmm1 is still the game's */
    return F(settings, 0x208);
}
#define NEAR(a, b) (fabsf((a) - (b)) < 2e-3f)

int main(void) {
    game = mmap(0, 0xF000000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); assert(game != MAP_FAILED);
    /* push r12, r13; r13 = settings, r12 = range; xmm1 = its first float, xmm7 = the second; the site; xmm1 to +0x4BC as behind the real one */
    memcpy(game + PA_SITE - 18, "\x41\x54\x41\x55\x49\x89\xfd\x49\x89\xf4\xc5\xf8\x28\xf9\xc5\xf8\x28\xc8", 18);
    memcpy(game + PA_SITE + 9, "\xc4\xc1\x7a\x11\x8d\xbc\x04\x00\x00\x41\x5d\x41\x5c\xc3", 14);
    void *to = game + PA_SITE - 18; memcpy(&put, &to, 8);
    memcpy(game + PF_SPREAD, "\x80\x80\x0c\x0d\x80\x80\x0e\x0f\x80\x80\x80\x80\x80\x80\x80\x80", 16);
    F(game, PF_SECTORS) = F(game, PF_SECTORS + 4) = SECTOR;
    void *p = photo, *c = cam, *h = him, *none = NULL;
    memcpy(game + PF_DIRECTOR, &p, 8); memcpy(photo + 0x2C0, &c, 8); memcpy(game + PA_WHO, &h, 8);
    F(range, 0x64) = 20;
    F(cam, 0x30) = 0.6f; F(cam, 0x34) = 0.8f;                 /* looks level */
    *(struct place *)(void *)(cam + 0x50) = (struct place){ 510, 10, 30, 3, -2 };
    *(struct place *)(void *)(him + 0x70) = (struct place){ 1, 14, 31, 4, -2 };              /* 3 m and 4 m on, over the edge of a sector: 5 m */

    line(&gPA[0], gPA[0].new_); line(&gPA[1], gPA[1].orig);
    for (int i = 0; i < 100; i++) assert(NEAR(at(i), (float)i / 50));                        /* off: the slider's */
    line(&gPA[1], gPA[1].new_); frame += 500;
    for (int i = 0; i < 100; i++) assert(NEAR(at(i < 20 ? 400 + i : 58), 5));                /* the script puts the slider somewhere in the first second */
    assert(NEAR(at(59), 5));                                                                 /* one step, the rounding of a slider */
    F(him, 0x70) += 6; F(him, 0x74) += 8; assert(NEAR(at(58), 15));                          /* it follows */
    F(him, 0x70) += 8; F(him, 0x74) -= 6; assert(NEAR(at(58), 15));                          /* along the view: to the side makes no difference */
    F(him, 0x70) += 60; F(him, 0x74) += 80; assert(NEAR(at(58), 115));                       /* also past the slider's end */
    assert(NEAR(at(61), 1.22f) && NEAR(at(300), 6) && NEAR(at(300), 6));                     /* by hand */
    assert(NEAR(at(58), 115));                                                               /* Restore Default */
    F(him, 0x70) -= 600; assert(NEAR(at(58), 1.16f));                                        /* behind the camera: the slider's */
    F(him, 0x70) += 600; memcpy(game + PA_WHO, &none, 8); assert(NEAR(at(58), 1.16f));
    memcpy(game + PA_WHO_ELSE, &h, 8); assert(NEAR(at(58), 115));
    memcpy(photo + 0x2C0, &none, 8); assert(NEAR(at(58), 1.16f)); memcpy(photo + 0x2C0, &c, 8);
    assert(NEAR(at(300), 6)); frame += 500; for (int i = 0; i < 90; i++) assert(NEAR(at(300), 115));   /* opened again: autofocus again */
    puts("Photo Studio autofocus: ok");
    return 0;
}
