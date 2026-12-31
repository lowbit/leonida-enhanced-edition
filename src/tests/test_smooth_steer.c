/* needs: gSS */
/* Smooth steering from stick to pad object: the real hook and cave (the bytes in game/<version>/) run here. The curve is for
   driving only; hot-wiring and the game's other stick games get the plain stick. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#include "patches.h"

#define IMAGE 0xE840000u
#define STATE 0xE803880u
enum { CAR = 2, OBJECT = 4 };

static uint8_t *image, player[0x100], vehicle[0x40], tables[0x480], seat[0x900];
static uint16_t slots[0x100];

static void put32(void *p, uint32_t v) { memcpy(p, &v, 4); }
static void put64(void *p, const void *v) { uint64_t a = (uint64_t)v; memcpy(p, &a, 8); }
static uint32_t curved(void) { uint32_t n; memcpy(&n, image + STATE + 8, 4); return n; }
static void write_line(const struct pline *l) {
    for (uint32_t i = 0; i < l->n; i++) {
        unsigned v;
        assert(sscanf(l->new_ + 2 * i, "%2x", &v) == 1);
        image[l->rva + i] = (uint8_t)v;
    }
}
static void stick_game(int kind, uint32_t state) {
    memset(seat + 0x790, 0, 11 * 4);
    put32(seat + 0x790 + 4 * kind, state);
}

/* the game's stick store with the hook in it, for one pad (the call stays out of the red zone) */
static float store(uint8_t *pad, float x, float y) {
    float v[4] = { x, y, 0, 0 }, out[2];
    void *site = image + gSS[1].rva;
    __asm__ volatile("vmovups %[v], %%xmm8\n\tlea -128(%%rsp), %%rsp\n\tcall *%[site]\n\tlea 128(%%rsp), %%rsp"
                     : : [v] "m" (v), [site] "r" (site), "b" (pad) : "xmm8", "memory", "cc");
    memcpy(out, pad + 0x38, 8);
    assert(out[1] == y);
    return out[0];
}
static float curve(float x) { return x * (0.4f + 0.6f * x * x); }

/* The stick as hot-wiring sees it: the input code (0x889490) cuts 0.13 off each axis, then the length must be 0.9375
   (0x5EE8D30). Of 100 directions between up and right with the stick at the rim, how many can count? */
static float axis(float v) { return fabsf(v) <= 0.13f ? 0 : (fabsf(v) - 0.13f) / 0.87f; }
static int directions(void) {
    int n = 0;
    for (int i = 0; i < 100; i++) {
        float t = (float)i / 100, d = 1 + t * t, y = (1 - t * t) / d, x = axis(store(image + PAD0, 2 * t / d, y));
        n += x * x + axis(y) * axis(y) >= 0.9375f * 0.9375f;
    }
    return n;
}

int main(void) {
    image = mmap(NULL, IMAGE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(image != MAP_FAILED);
    assert(sizeof gSS / sizeof *gSS == 2 && gSS[0].rva + gSS[0].n <= STATE);
    write_line(&gSS[0]); write_line(&gSS[1]);
    image[gSS[1].rva + 5] = 0xC3;                             /* ret after the store */

    put64(image + PLAYER_PED, player);
    put32(player + 0x9C, 0x60000);                            /* the first ped */
    put32(image + ENTITY_POOL, 0x80);
    put64(image + ENTITY_POOL + 0xC, slots);
    put64(image + ENTITY_POOL + 0x1C, tables);
    put64(tables + 0x470, seat); put32(tables + 0x478, sizeof seat);
    put64(seat + 0x8A8, vehicle);
    vehicle[0x30] = CAR;
    slots[0x47] = 0;

    uint8_t *pad = image + PAD0, *pad1 = pad + 0x5C0;
    assert(store(pad, 0.5f, 0.2f) == 0.5f && !curved());      /* on foot */
    put32(seat + 0x10, 0x20);                                 /* in a car */
    for (int i = -10; i <= 10; i++) assert(fabsf(store(pad, (float)i / 10, 0.2f) - curve((float)i / 10)) < 1e-6f);
    assert(curved() == 21 && store(pad, 1, 0) == 1 && store(pad, -1, 0) == -1);
    assert(store(pad1, 0.5f, 0.2f) == 0.5f);                  /* the second pad */
    vehicle[0x30] = OBJECT;
    assert(store(pad, 0.5f, 0.2f) == 0.5f);
    vehicle[0x30] = CAR;

    static const float share[] = { 0.65f, 0.4f, 0.2f };      /* light, medium, strong: the state the payload writes */
    for (int k = 0; k < 3; k++) {
        float a = share[k], x = 0.5f;
        memcpy(image + STATE, &a, 4);
        assert(fabsf(store(pad, x, 0.2f) - x * (a + (1 - a) * x * x)) < 1e-6f);
        assert(store(pad, 1, 0) == 1 && store(pad, -1, 0) == -1);
    }
    memset(image + STATE, 0, 4);

    for (int kind = 1; kind <= 10; kind++)                    /* a stick game runs in states 1 and 2 only */
        for (uint32_t state = 0; state <= 5; state++) {
            uint32_t before = curved();
            stick_game(kind, state);
            int plain = state == 1 || state == 2;
            assert(fabsf(store(pad, 0.5f, 0.2f) - (plain ? 0.5f : curve(0.5f))) < 1e-6f);
            assert(curved() == before + !plain);
        }

    stick_game(1, 1);
    assert(directions() == 100);
    stick_game(1, 5);
    assert(directions() < 50);                                /* with the curve most directions could never count */
    puts("Smooth steering while driving and hot-wiring passed");
    return 0;
}
