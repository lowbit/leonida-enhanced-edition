/* needs: HAS_RADIO */
/* held_text.h: the UI texts that are held and still have the game's string get our label, and nothing else in the pool is touched. The pool is made here as
   the game's own text factory leaves it (run in the emulator for both versions: the same key gives the same text while it is held). */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#define KEY 0xFD094486u
enum { MANY = 600, FROM = 0x5000, TO = 0x6000 };
struct text { uint64_t vt; uint16_t owners; uint8_t a[6]; uint64_t str, b[2]; uint32_t key; uint8_t kind, c[2], flags; };
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000;
static struct { uint64_t at; uint32_t size, count; uint64_t used, free, links, mark; } pool; static struct text T[MANY], was[MANY]; static uint64_t where;
static int gone, reads, closes, fails, writes, stopped, stops, no_stop; static char logged[1024];   /* closes, fails: at this read */
static struct text *changes, then;                               /* this text has become another one by the time the game stands still */
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
static int told;                                                 /* the close was noticed */
static int own_gone(pid_t p) { (void)p; return told = gone; }
static int game_stop(void) { if (own_gone(g_pid) || no_stop) return -1; assert(!stopped); stopped = 1; stops++; if (changes) *changes = then; return 0; }
static void game_cont(void) { assert(stopped); stopped = 0; }
static int rc_rd(uint64_t a, void *v, size_t n);
static int phys_rw(uint64_t a, void *v, size_t n, int w) {       /* through the page tables: never of a game that is gone, and here only while it is stopped */
    assert(!gone && stopped && a >= (uint64_t)T && a < (uint64_t)(T + MANY) && (a - (uint64_t)T) % sizeof *T == (w ? offsetof(struct text, str) : 0) && n == (w ? 8 : sizeof *T));
    memcpy(w ? (void *)a : v, w ? v : (void *)a, n); writes += w; return !w && ++reads == fails ? -1 : 0;
}
#include "held_text.h"
static int rc_rd(uint64_t a, void *v, size_t n) {
    assert(!stopped);
    if (gone) return -1;                                         /* asks for the process: it only fails */
    reads++;
    if (a == g_base + HELD_TEXTS) { assert(n == 8); memcpy(v, &where, 8); }
    else if (a == (uint64_t)&pool) { assert(n <= sizeof pool); memcpy(v, &pool, n); }
    else { assert(a >= (uint64_t)T && a + n <= (uint64_t)(T + MANY)); memcpy(v, (void *)a, n); }
    if (reads == closes) gone = 1;
    return reads == fails ? -1 : 0;                              /* a failed read can have brought all of it: it does not count */
}
static struct text ours(void) { return (struct text){ .vt = g_base + HELD_TEXT_VT, .owners = 1, .str = FROM, .key = KEY, .flags = 4 }; }
static void fresh(void) {
    told = gone = reads = closes = fails = writes = stops = no_stop = 0; changes = NULL; logged[0] = 0; where = (uint64_t)&pool; memset(&pool, 0, sizeof pool); pool.at = (uint64_t)T; pool.size = 0x30; pool.count = MANY;
    for (int i = 0; i < MANY; i++) { T[i] = ours(); T[i].key = 0x1000u + (uint32_t)i; T[i].str = 0x9000u + (uint64_t)i; }
}
static int moved(void) {                                         /* how many, and nothing but their strings changed */
    writes = 0; memcpy(was, T, sizeof T); int n = held_text_move(KEY, FROM, TO), k = 0; assert(n == writes && !stopped);
    if (changes) was[changes - T] = then;
    for (int i = 0; i < MANY; i++) { if (T[i].str == TO && was[i].str == FROM) { k++; was[i].str = TO; } }
    assert(k == n && !memcmp(was, T, sizeof T)); return n;
}
int main(void) {
    static const int AT[] = { 0, 255, 256, 511, 599 };
    fresh(); assert(!moved() && !stops && strstr(logged, "600 places in the game's pool of texts, 0 with"));   /* nobody holds it: the game is not stopped for that */
    for (int i = 0; i < 5; i++) { fresh(); T[AT[i]] = ours(); assert(moved() == 1 && T[AT[i]].str == TO); assert(!moved()); }
    fresh(); pool.count = 257; T[256] = ours(); assert(moved() == 1);   /* alone in the last part */
    fresh(); T[3] = T[300] = ours(); T[300].kind = 2; T[300].owners = 9; assert(moved() == 2 && stops == 1 && strstr(logged, "600 places in the game's pool of texts, 2 with"));   /* two sizes of it */
    fresh(); for (int i = 0; i < 9; i++) T[i] = ours(); assert(moved() == 8);   /* never so many */
    /* one thing is different: left alone */
    for (int i = 0; i < 5; i++) {
        fresh(); struct text *t = &T[40]; *t = ours();
        if (i == 0) t->key++; else if (i == 1) t->str = TO - 1; else if (i == 2) t->owners = 0; else if (i == 3) t->flags = 0xFB; else t->vt += 8;
        assert(!moved());
    }
    for (int i = 0; i < 4; i++) {                                /* let go between the two looks, and its place taken for another text */
        fresh(); T[40] = then = ours(); changes = &T[40]; T[41] = ours();
        if (i == 0) then.owners = 0; else if (i == 1) then.key++, then.str = 0x7777; else if (i == 2) then.str = 0x7777, then.flags = 0; else then.key++;
        assert(moved() == 1 && T[41].str == TO && stops == 1);
    }
    fresh(); T[40] = ours(); no_stop = 1; assert(!moved());      /* it cannot be stopped */
    /* a pool we do not know, or none */
    fresh(); T[1] = ours(); where = 0; assert(!moved()); where = (uint64_t)&pool; pool.at = 0; assert(!moved()); pool.at = (uint64_t)T + 4; assert(!moved()); pool.at = (uint64_t)T; pool.size = 0x38; assert(!moved() && strstr(logged, "not as we know it") && strstr(logged, "600 places, 56 bytes each") && !stops);
    pool.size = 0x30; logged[0] = 0; pool.count = 0x10001; assert(!moved() && strstr(logged, "65537 places")); pool.count = 0; assert(!moved()); pool.count = 1; assert(!moved()); pool.count = 2; assert(moved() == 1);
    /* a read that fails and a game that closes, at every read */
    for (int i = 1; i < 8; i++) { fresh(); T[599] = ours(); fails = i; assert(moved() == (i > 6)); }
    for (int i = 1; i < 6; i++) { fresh(); T[599] = ours(); closes = i; assert(!moved() && told && !stops && !strstr(logged, "not as we")); }
    puts("held texts get our label, nothing else is touched: ok");
    return 0;
}
