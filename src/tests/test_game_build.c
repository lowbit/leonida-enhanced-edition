/* The version check and the patch lines of one version of the game (game/<version>/ on the include path).
   Without arguments: the check's logic, and that the lines are well formed. With the unpacked eboot of this version and
   that of the other one, in this order: every original byte is the file's, and each file is only ever taken for its own
   version, whichever set of windows is asked first. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "patches.h"
#include "game_build.h"
#include "game/01.003.001/build.h"
static const char *const version_new = GAME_VERSION;
#undef GAME_VERSION
#undef GAME_CORE
#undef GAME_READY
#define game_signatures signatures_old
#include "game/01.002.001/build.h"
static const char *const version_old = GAME_VERSION;
#undef GAME_VERSION
#undef GAME_CORE
#undef GAME_READY
#undef game_signatures
#define signatures_new game_signatures

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define BASE 0x400000u

/* an unpacked eboot: RVA = virtual address in its program headers */
struct image { unsigned char *data; size_t size; };
static struct image load(const char *path) {
    struct image m = {0};
    FILE *f = fopen(path, "rb");
    assert(f && !fseek(f, 0, SEEK_END));
    m.size = (size_t)ftell(f);
    rewind(f);
    m.data = malloc(m.size);
    assert(m.data && fread(m.data, 1, m.size, f) == m.size && !fclose(f));
    return m;
}
static const unsigned char *at(const struct image *m, uint64_t rva, size_t n) {   /* NULL: not in the file */
    uint64_t phoff; uint16_t phnum;
    memcpy(&phoff, m->data + 0x20, 8); memcpy(&phnum, m->data + 0x38, 2);
    for (unsigned i = 0; i < phnum; i++) {
        uint32_t type; uint64_t off, va, filesz;
        const unsigned char *p = m->data + phoff + 56 * i;
        memcpy(&type, p, 4); memcpy(&off, p + 8, 8); memcpy(&va, p + 16, 8); memcpy(&filesz, p + 32, 8);
        if (type == 1 && rva >= va && rva + n <= va + filesz) return m->data + off + (rva - va);
    }
    return NULL;
}
static size_t occurrences(const struct image *m, const uint8_t *b, size_t n) {
    size_t k = 0;
    for (const unsigned char *p = m->data, *e = p + m->size - n; p <= e && (p = memchr(p, b[0], (size_t)(e - p) + 1)); p++) k += !memcmp(p, b, n);
    return k;
}

/* ---- the check's logic, on made-up memory: every window readable, one of them changed, unreadable or not loaded yet */
static const struct game_core cores[] = {
    { "", signatures_new, COUNT(signatures_new), NULL, NULL }, { "", signatures_old, COUNT(signatures_old), NULL, NULL } };
static const struct game_window *shown;       /* the version in memory */
static size_t nshown, bad_window; static enum { FINE, FAILS, CHANGED, ZERO } bad;
static int read_window(uint64_t va, void *dst, size_t n) {
    memset(dst, 0x90, n);
    for (size_t i = 0; i < nshown; i++) {
        if (va != BASE + shown[i].rva) continue;
        memcpy(dst, shown[i].bytes, n);
        if (i != bad_window) continue;
        if (bad == FAILS) return -1;
        if (bad == CHANGED) ((uint8_t *)dst)[n - 1] ^= 1;
        if (bad == ZERO) memset(dst, 0, n);
    }
    return 0;
}
static const struct image *image;
static int read_image(uint64_t va, void *dst, size_t n) {
    const unsigned char *p = at(image, va - BASE, n);
    if (!p) return -1;
    memcpy(dst, p, n);
    return 0;
}
static void check_logic(void) {
    const struct game_core *both[] = { &cores[0], &cores[1] }, *turned[] = { &cores[1], &cores[0] }, *got;
    assert(game_windows_check(signatures_new, COUNT(signatures_new), 0, read_window) == GAME_UNREADABLE);
    for (int v = 0; v < 2; v++) {
        shown = cores[v].windows; nshown = cores[v].nwindows;
        for (bad_window = 0; bad_window < nshown; bad_window++) {
            static const enum game_build want[] = { GAME_MATCH, GAME_UNREADABLE, GAME_MISMATCH, GAME_UNREADABLE };
            for (bad = FINE; bad <= ZERO; bad++) {
                assert(game_windows_check(shown, nshown, BASE, read_window) == want[bad]);
                got = NULL;
                assert(game_pick(both, 2, BASE, read_window, &got) == want[bad] && got == (bad ? NULL : &cores[v]));
                got = NULL;
                assert(game_pick(turned, 2, BASE, read_window, &got) == want[bad] && got == (bad ? NULL : &cores[v]));
            }
        }
    }
    assert(game_title_known("PPSA38500") && game_title_known("PPSA01547") && game_title_known("PPSA29660"));
    assert(!game_title_known("PPSA3850") && !game_title_known("CUSA38500") && !game_title_known(""));
}

/* ---- the lines */
static const struct game_window *own; static size_t nown;      /* this version's windows */
static size_t rows, matched, free_places;
static int inside(const struct pline *l, uint32_t lo, uint32_t hi) { return l->rva >= lo && (uint64_t)l->rva + l->n <= hi; }
static void check_lines(const struct pline *lines, size_t n, const struct image *m) {
    static const char hex[] = "0123456789abcdefABCDEF";
    if (!IS_HERE(lines)) {
        for (size_t i = 0; i < n; i++) assert(!lines[i].n && !lines[i].rva && !*lines[i].orig && !*lines[i].new_);
        return;
    }
    for (size_t i = 0; i < n; i++, rows++) {
        const struct pline *l = &lines[i];
        assert(l->n && l->n <= 2048 && strlen(l->orig) == 2 * l->n && strlen(l->new_) == 2 * l->n);
        assert(strspn(l->orig, hex) == 2 * l->n && strspn(l->new_, hex) == 2 * l->n);
        for (size_t j = 0; j < nown; j++)      /* a restarted payload has to know a patched game */
            assert((uint64_t)l->rva + l->n <= own[j].rva || l->rva >= own[j].rva + sizeof own[j].bytes);
        if (inside(l, TEXT_TAIL_LO, TEXT_TAIL_HI) || inside(l, BSS_TAIL_LO, BSS_TAIL_HI) || inside(l, 0xE800000, 0xE840000)) {
            assert(strspn(l->orig, "0") == 2 * l->n);           /* only the running game can show that it is free */
            free_places++;
            continue;
        }
        if (!m) continue;
        const unsigned char *p = at(m, l->rva, l->n);
        for (size_t j = 0; j < l->n; j++) {
            unsigned b;
            assert(sscanf(l->orig + 2 * j, "%2x", &b) == 1);
            if (!p || p[j] != b) { fprintf(stderr, "original bytes differ from the file at RVA %#x\n", l->rva); abort(); }
        }
        matched++;
    }
}
static void check_patches(const struct image *m) {
    size_t here = 0;
    rows = matched = free_places = 0;
    for (size_t i = 0; i < COUNT(GROUPS); i++) {
        if (GROUPS[i].n) check_lines(GROUPS[i].l, (size_t)GROUPS[i].n, m);
        here += (size_t)supported_setting(&GROUPS[i]);
    }
#define ALONE(g) check_lines(g, COUNT(g), m)
    ALONE(gHZK); ALONE(gHZ1); ALONE(g3_xml); ALONE(gCFS); ALONE(gNP); ALONE(gDM); ALONE(gCD); ALONE(gWR); ALONE(gLH); ALONE(gSE); ALONE(gCAL);      /* groups without a setting */
    if (m) {
        static const uint8_t pad_site[7] = { 0x83, 0xbb, 0xb0, 0x05, 0x00, 0x00, 0x00 };   /* vipatch.c OL_ORIG */
        assert(!memcmp(at(m, OL_SITE, 7), pad_site, 7) && OL_BACK == OL_SITE + 7);
        printf("%zu original places match the file\n", matched);
    }
    printf("%zu of %zu settings here, %zu lines, %zu of them in free places\n", here, COUNT(GROUPS), rows, free_places);
}

int main(int argc, char **argv) {
    const int is_new = TEXT_TAIL_LO == 0x8EC92CCu;
    own = is_new ? signatures_new : signatures_old; nown = is_new ? COUNT(signatures_new) : COUNT(signatures_old);
    check_logic();
    assert(argc == 1 || argc == 3);
    check_patches(NULL);
    const struct game_core *both[] = { &cores[0], &cores[1] }, *turned[] = { &cores[1], &cores[0] };
    for (int i = 1; i < argc; i++) {
        struct image m = load(argv[i]);
        int v = is_new == (i == 1) ? 0 : 1;                      /* which version this file is */
        const struct game_core *a = NULL, *b = NULL;
        image = &m;
        assert(game_pick(both, 2, BASE, read_image, &a) == GAME_MATCH && a == &cores[v]);
        assert(game_pick(turned, 2, BASE, read_image, &b) == GAME_MATCH && b == &cores[v]);
        enum window_answer got;                                  /* the way for firmware 14.00 and newer: this version has bytes at the other one's windows too */
        a = b = NULL;
        assert(game_ask(both, 2, BASE, read_image, &a, &got) == GAME_MATCH && a == &cores[v] && got == WINDOW_READ);
        assert(game_ask(turned, 2, BASE, read_image, &b, &got) == GAME_MATCH && b == &cores[v]);
        assert(game_windows_check(cores[!v].windows, cores[!v].nwindows, BASE, read_image) == GAME_MISMATCH);
        for (size_t j = 0; j < cores[v].nwindows; j++) assert(occurrences(&m, cores[v].windows[j].bytes, 16) == 1);
        for (size_t j = 0; j < cores[!v].nwindows; j++) assert(occurrences(&m, cores[!v].windows[j].bytes, 16) == 0);
        printf("%s is %s and nothing else\n", argv[i], v ? version_old : version_new);
        if (i == 1) check_patches(&m);
        free(m.data);
    }
    puts(argc == 3 ? "version check and patch lines pass, against both files" : "version check and patch lines pass (no game files)");
    return 0;
}
