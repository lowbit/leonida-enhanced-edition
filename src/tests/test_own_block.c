/* The own memory block (own_ensure in vipatch.c) in a simulated game: made, found again by the next payload run, and left alone when
   something else lies behind the game. This test cuts the section out of vipatch.c, and compiles and runs itself a second time
   with it (OWN_SOURCE). */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>
#include "shared.h"

#ifndef OWN_SOURCE
int main(void) {
    static char text[1 << 20], cmd[1024];
    char dir[] = "/tmp/own-XXXXXX", path[64], game[512];
    FILE *f = fopen("vipatch.c", "r");                          /* tests/run.sh starts the tests in src/ */
    assert(f);
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    fclose(f);
    char *from = strstr(text, "#define OWN_RVA "), *to = from ? strstr(from, "\nstatic uint64_t settings_obj(") : NULL;
    assert(from && to && mkdtemp(dir));                         /* the section moved: adjust the two markers */
    snprintf(path, sizeof path, "%s/section.c", dir);
    f = fopen(path, "w");
    assert(f && fwrite(from, 1, (size_t)(to - from) + 1, f) == (size_t)(to - from) + 1 && !fclose(f));
    snprintf(game, sizeof game, "game/%s", TEXT_TAIL_LO == 0x8EC92CCu ? "01.003.001" : "01.002.001");
    snprintf(cmd, sizeof cmd, "cc -std=c11 -Wall -Wextra -Werror -Wno-unused -O2 -I. -I%s '-DOWN_SOURCE=\"%s\"' tests/test_own_block.c -o %s/run && %s/run",
             game, path, dir, dir);
    int r = system(cmd);
    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    assert(!system(cmd));
    return r != 0;
}
#else

struct pgroup { const char *name; int def, n; const struct pline *l; };
#define BLOCK 0xE800000u
#define SIZE  0x40000u
#define PAGE  0x4000u
static uint64_t base, g_cr3 = 1;
static uint8_t *game, block[SIZE], before[SIZE];
static int present[SIZE / PAGE];                               /* the block's 16 pages */
static int protects, protect_fails, writes, runs, unread, exec, dies_at;
static int64_t clock_ms;
static char logged[1 << 16];
static void lg(const char *f, ...) {
    size_t k = strlen(logged);
    va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k - 1, f, a); va_end(a);
    strcat(logged, "\n");
}
#define lg_step lg
static int64_t now_ms(void) { return clock_ms; }
static uint64_t proc_cr3(pid_t pid) { (void)pid; return g_cr3; }
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
static int phys_rw(uint64_t va, void *b, size_t n, int wr) {
    uint64_t r = va - base;
    if (r + n <= BLOCK) { if (wr) memcpy(game + r, b, n); else memcpy(b, game + r, n); return 0; }
    r -= BLOCK;
    assert(r + n <= SIZE);
    if (!present[r / PAGE] || (unread && n == 8)) return -1;
    if (wr) { memcpy(block + r, b, n); writes++; } else memcpy(b, block + r, n);
    return 0;
}
static int mapped;                                             /* by the loader: a page is there once it is written */
static int proc_rw(pid_t pid, uint64_t va, void *b, size_t n, int wr) {
    uint64_t r = va - base - BLOCK;
    assert(wr && r + n <= SIZE && mapped && pid == 7);
    if (dies_at && !--dies_at) return -1;
    present[r / PAGE] = 1;
    return phys_rw(va, b, n, 1);
}
static int kernel_mprotect(pid_t pid, intptr_t a, size_t n, int prot) {
    (void)pid; (void)prot;
    assert((uint64_t)a == base + BLOCK && n == SIZE);
    protects++;
    if (protect_fails) return -1;
    exec = 1;
    return 0;
}
static int kernel_dynlib_handle(pid_t pid, const char *name, uint32_t *h) { (void)pid; (void)name; *h = 3; return 0; }
static intptr_t kernel_dynlib_dlsym(pid_t pid, uint32_t h, const char *name) { (void)pid; (void)h; assert(!strcmp(name, "mmap")); return 0x880001000; }
static int fake_kill(pid_t pid, int sig) { (void)pid; (void)sig; return 0; }
static int fake_usleep(unsigned us) {                          /* the pad thread, when the site leads into the loader */
    struct { uint64_t fn; uint32_t req, prot; uint64_t res; } st;
    clock_ms += us / 1000 + 1;
    memcpy(&st, game + OL_S, sizeof st);
    if (game[OL_SITE] != 0xE9 || st.req != 1) return 0;
    if (st.fn == 0x880001000) {                                /* mmap with MAP_FIXED | MAP_EXCL */
        int taken = mapped;
        for (unsigned i = 0; i < SIZE / PAGE; i++) taken |= present[i];
        st.res = taken ? (uint64_t)-1 : base + BLOCK;
        mapped |= !taken;
    } else {
        assert(st.fn == base + BLOCK + 0x3F000 && block[0x3F000] == 0xB8 && exec);
        uint32_t n; memcpy(&n, block + 0x3F100, 4); n++; memcpy(block + 0x3F100, &n, 4);
        st.res = 0x56495032; runs++;
    }
    st.req = 2;
    memcpy(game + OL_S, &st, sizeof st);
    return 0;
}
#define kill fake_kill
#define usleep fake_usleep
#include OWN_SOURCE

static int has(const char *s) { return strstr(logged, s) != NULL; }
static void next_payload(void) {
    g_own = g_own_gone = g_own_mapped = g_own_claimed = 0;
    protects = writes = runs = 0; logged[0] = 0;
    memcpy(before, block, SIZE);
}
static void new_game(void) {
    memcpy(game + OL_SITE, OL_ORIG, 7);
    memset(game + OL_S, 0, 24); memset(game + OL_CAVE, 0, 128);
    memset(present, 0, sizeof present); memset(block, 0, SIZE);
    mapped = exec = protect_fails = unread = dies_at = 0;
    next_payload();
}
static void untouched(void) {
    assert(!writes && !protects && !runs && !mapped && !exec && !g_own && !g_own_mapped && !memcmp(before, block, SIZE));
}
static void put(uint32_t rva, uint64_t v) { memcpy(block + (rva - BLOCK), &v, 8); }

int main(void) {
    static const uint64_t BASES[] = { 0x400000, 0x119d8000, 0x7f12345f8000 };
    assert((game = calloc(1, BLOCK)));
    for (int b = 0; b < 3; b++) {
        base = BASES[b];
        new_game();                                            /* made: marked, tested, and found by the next run */
        assert(own_ensure(7, base) == 1 && g_own && runs == 1 && protects == 1);
        next_payload();
        assert(own_ensure(7, base) == 1 && !writes && !protects && !runs && has("exec test passed in an earlier run"));

        for (int k = 0; k < 4; k++) {                          /* something else there: zeros, other bytes, one mark's place full, the last page free */
            new_game();
            for (unsigned i = 0; i < SIZE / PAGE - (k == 3); i++) present[i] = 1;
            if (k == 1 || k == 3) for (unsigned i = 0; i < SIZE; i++) block[i] = (uint8_t)(i * 7 + 1);
            if (k == 2) put(OWN_OURS, OWN_OURS_MAGIC ^ 1);
            next_payload();
            assert(own_ensure(7, base) == 0);
            untouched();
            assert(has(k == 3 ? "mods in the block are off" : "does not carry Leonida's mark"));
        }
        new_game();                                            /* a block of 2.1.1: its exec test's mark only */
        memset(present, 1, sizeof present); put(OWN_MARK, OWN_MAGIC); next_payload();
        assert(own_ensure(7, base) == 1 && !writes && !protects && !runs);

        new_game(); protect_fails = 1;                         /* never executable in the first run: ours all the same, tried again by the next one */
        assert(own_ensure(7, base) == OWN_LATER && !runs && !g_own);
        put(BLOCK + 0x100, 0x1234); next_payload();
        assert(own_ensure(7, base) == OWN_LATER && !runs && !writes && has("never proven executable"));
        protect_fails = 0; next_payload();
        assert(own_ensure(7, base) == 1 && runs == 1 && !memcmp(before, block, 0x3F000));   /* what is in it stays */

        new_game(); dies_at = 9;                               /* the first run ended before the mark: not known as ours */
        assert(own_ensure(7, base) == OWN_LATER);
        memset(present, 1, sizeof present); put(OWN_OURS, 0); next_payload(); mapped = exec = 0;
        assert(own_ensure(7, base) == 0); untouched();

        new_game(); memset(present, 1, sizeof present); unread = 1; next_payload();   /* not readable now: later, and nothing done */
        assert(own_ensure(7, base) == OWN_LATER); untouched();
    }
    puts("the own block is known by its marks, other memory behind the game stays as it is");
    return 0;
}
#endif
