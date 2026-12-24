/* needs: HAS_RADIO g_names */
/* The text lookup site after an earlier payload run borrowed it (names_site.h): in this build's game, in a 2.0.0 game,
   and with the names code gone or changed. */
#include <assert.h>
#include <stdarg.h>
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

static uint8_t *image;
static int notes, writes, unreadable;
static void lg(const char *f, ...) { (void)f; }
static void notify(const char *f, ...) { notes++; assert(strstr(f, "Restart GTA VI")); }
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "tab_base.h"
#pragma GCC diagnostic pop
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    if (unreadable && va == 0xE818800) return -1;
    if (wr) { memcpy(image + va, b, n); writes++; } else memcpy(b, image + va, n);
    return 0;
}
#include "names_site.h"

static uint32_t target(const uint8_t *site) { int32_t rel; assert(site[0] == 0xE9); memcpy(&rel, site + 1, 4); return CAP_SITE + 5 + (uint32_t)rel; }
int main(void) {
    assert((image = calloc(1, 0xE840000)));
    assert(target(CAP_SITE_PAY) == NAMES_CODE && target(CAP_SITE_NEW) == CAP_CAVE);
    const struct pline *code = NULL;
    for (size_t i = 0; i < sizeof g_names / sizeof *g_names; i++) {
        uint8_t b[8];
        if (g_names[i].rva == NAMES_CODE) code = &g_names[i];
        if (g_names[i].rva == CAP_SITE) assert(hexb(g_names[i].new_, b, 8) == 8 && !memcmp(b, CAP_SITE_PAY, 8));
    }
    assert(code && code->n <= 128);
    uint8_t *site = image + CAP_SITE;
    memcpy(site, CAP_SITE_NEW, 8);                          /* a 2.0.0 game: its code is elsewhere, ours is zeros */
    names_site_reset(0); assert(!memcmp(site, CAP_SITE_NEW, 8) && !writes && notes == 1);
    assert(names_site_capture(0, 0) == -1 && !writes);      /* nor by the radio's own way back */
    hexb(code->new_, image + code->rva, (int)code->n);
    image[code->rva + code->n - 1] ^= 1; names_site_reset(0); assert(!writes);   /* not quite ours */
    image[code->rva + code->n - 1] ^= 1;
    unreadable = 1; names_site_reset(0); assert(!writes); unreadable = 0;
    notes = 0; names_site_reset(0); assert(!memcmp(site, CAP_SITE_PAY, 8) && writes == 1 && !notes);   /* this build */
    names_site_reset(0); assert(writes == 1);
    int capture;
    writes = 0; assert(!names_site_capture(0, 1) && !memcmp(site, CAP_SITE_NEW, 8) && !names_site_read(0, &capture) && capture);
    assert(!names_site_capture(0, 1) && writes == 1);
    assert(!names_site_capture(0, 0) && !memcmp(site, CAP_SITE_PAY, 8) && !names_site_read(0, &capture) && !capture && !names_site_capture(0, 0) && writes == 2);
    memcpy(image + CAP_SITE, "\x55\x48\x89\xe5\x41\x57\x41\x56", 8); writes = notes = 0;   /* the game's bytes, or 2.0.0's names jump */
    names_site_reset(0); assert(!writes && !notes);
    memcpy(image + CAP_SITE, "\xe9\x3b\x1c\x0b\x07\x90\x90\x90", 8);
    names_site_reset(0); assert(!writes && !notes);
    assert(names_site_capture(0, 1) == -1 && !writes);
    puts("Text lookup site checks passed");
    return 0;
}
