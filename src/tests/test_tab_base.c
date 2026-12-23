/* needs: g_names */
/* The LEONIDA tab for a game loaded at any place (tab_base.h): the lines are written into an empty game and then followed as the
   game's menu follows them, pointer by pointer. The place every console up to 13.60 uses, one of firmware 14.00, one between
   2 and 4 GB and one above 4 GB. */
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#pragma GCC diagnostic pop
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
#include "tab_base.h"

#define IMAGE    0xE840000u
#define ROW_LIST 0xE805C00u          /* src/port/tabrows.py */
#define LABELS   0xE806400u
static const uint64_t BASES[] = { TAB_BASE, 0x119d8000, 0xb0000000, 0x7f12345f8000 };
#define N(a) (int)(sizeof(a) / sizeof((a)[0]))
static uint8_t *image; static uint64_t base;

static uint8_t *at(uint64_t va, size_t n) { assert(va >= base && va - base + n <= IMAGE); return image + (va - base); }
static uint64_t q(uint64_t va) { uint64_t v; memcpy(&v, at(va, 8), 8); return v; }
static uint32_t d(uint64_t va) { uint32_t v; memcpy(&v, at(va, 4), 4); return v; }
static const char *label(uint32_t hash) {                      /* the text lookup's way: list, text object, text */
    for (uint64_t i = 0, n = q(base + LABELS); i < n; i++)
        if (q(base + LABELS + 8 + 16 * i) == hash) return (const char *)at(q(q(base + LABELS + 16 + 16 * i) + 8), 1);
    abort();
}
static void put_all(void) {
    memset(image, 0, IMAGE);
    for (int i = 0; i < N(g_names); i++) assert(line_new(base, &g_names[i], image + g_names[i].rva, (int)g_names[i].n) == (int)g_names[i].n);
}
/* One text for the whole tab: every row's place, value, name, section and description, without a word about base. */
static int describe(char *out, size_t size) {
    size_t k = 0; int rows = 0;
    uint64_t text_class = 0;
    for (uint64_t i = 0, n = q(base + LABELS); i < n; i++) {   /* the keys are hashes and stay, all text objects share a class */
        uint64_t o = q(base + LABELS + 16 + 16 * i);
        assert(!text_class || q(o) == text_class); text_class = q(o);
        k += (size_t)snprintf(out + k, size - k, "%llx=%s\n", (unsigned long long)q(base + LABELS + 8 + 16 * i), (const char *)at(q(o + 8), 1));
    }
    for (int i = 0; i < 8; i++) k += (size_t)snprintf(out + k, size - k, "class %llx\n", (unsigned long long)(q(text_class + 8 * (unsigned)i) - base));
    for (uint64_t o; (o = q(base + ROW_LIST + 8 * (unsigned)rows)); rows++) {
        uint64_t rec = q(o + 0x60);
        assert(q(o) == o + 0x18 && q(o + 0x20) == o + 0x28 && q(o + 0x28) == o + 0x58);
        k += (size_t)snprintf(out + k, size - k, "row %llx value %llx class %llx %llx id %x: %s / %s / %s\n", (unsigned long long)(o - base),
                              (unsigned long long)(q(o + 0x10) - base), (unsigned long long)(q(o + 0x18) - base), (unsigned long long)(q(o + 0x58) - base),
                              d(o + 0x40), label(d(rec + 8)), label(d(rec + 16)), label(d(rec + 20)));
    }
    assert(k < size);
    return rows;
}

int main(void) {
    static char first[1 << 16], text[1 << 16];
    static uint8_t cur[2048 + 8], nw[2048], plain[2048];
    assert((image = calloc(1, IMAGE)));
    for (size_t i = 1; i < N_TAB_PTRS; i++) assert(g_names_ptrs[i] >= g_names_ptrs[i - 1] + 8);
    for (int b = 0; b < N(BASES); b++) {
        base = BASES[b];
        size_t moved = 0, same = 0;
        int objects = 0;
        put_all();
        int rows = describe(b ? text : first, sizeof text);
        assert(rows > 40 && (!b || !strcmp(first, text)));
        for (int i = 0; i < N(g_names); i++) {
            const struct pline *l = &g_names[i];
            hexb(l->new_, plain, sizeof plain); line_new(base, l, nw, sizeof nw);
            for (uint32_t o = 0; o < l->n; ) {                 /* only the pointers differ, and by the distance */
                size_t p = tab_ptr_first(&(struct pline){ l->rva + o, 8, "", "" });
                if (p == N_TAB_PTRS || g_names_ptrs[p] != l->rva + o) { assert(nw[o] == plain[o]); o++; same++; continue; }
                uint64_t v, w; memcpy(&v, plain + o, 8); memcpy(&w, nw + o, 8);
                assert(w - base == v - TAB_BASE && v - TAB_BASE < IMAGE); o += 8; moved++;
            }
            if (base == TAB_BASE) assert(!memcmp(nw, plain, l->n));
            memset(cur, 0xEE, sizeof cur);                     /* tab_area reads line after line into one buffer */
            assert(line_new(base, l, cur, (int)l->n) == (int)l->n && !memcmp(cur, nw, l->n));
            for (int k = 0; k < 8; k++) assert(cur[l->n + (uint32_t)k] == 0xEE);

            /* the game linked its own objects into ours: still ours. A pointer of ours gone, or the bytes for another place: not */
            int obj = tab_obj_ours(base, l, nw, nw);
            memcpy(cur, nw, l->n);
            if (l->n == 104) {
                assert(obj); objects++;
                memset(cur + 8, 0xAB, 8); memset(cur + 0x18, 0xAB, 8); memset(cur + 0x30, 0xAB, 0x28);
                assert(tab_obj_ours(base, l, cur, nw));
                static const uint32_t ours[] = { 0, 0x10, 0x20, 0x28, 0x58, 0x60 };
                for (int k = 0; k < N(ours); k++) {
                    memcpy(cur, nw, l->n); cur[ours[k]] ^= 8; assert(!tab_obj_ours(base, l, cur, nw));
                }
                assert(base == TAB_BASE || !tab_obj_ours(base, l, plain, nw));
            }
        }
        assert(moved == N_TAB_PTRS && same && objects == rows + 3);   /* and the three rows nothing lists */
    }
    /* any other line: its bytes as they stand, whatever the place */
    for (int i = 0; i < N(GROUPS); i++) for (int k = 0; k < GROUPS[i].n; k++) {
        const struct pline *l = &GROUPS[i].l[k];
        if (GROUPS[i].l == g_names) break;
        hexb(l->new_, plain, sizeof plain); line_new(BASES[1], l, nw, sizeof nw);
        assert(!memcmp(nw, plain, l->n));
    }
    printf("%zu pointers followed at %d places, the same tab each time\n", N_TAB_PTRS, N(BASES));
    return 0;
}
