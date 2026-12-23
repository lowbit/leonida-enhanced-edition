/* The Coke Baggie without an animation: 14 bytes of the game's item script. Its function "use item" has a way of its own that starts no action and gives the
   item's effect at once; after the change it goes there for the baggie alone. In place of the 14 bytes stood "one flag more if the last argument is set", which no
   caller sets. The script lies in the game's heap, loaded again at every start: it is found by the 45 bytes the change is in the middle of (they hold no
   address), and only if they are there exactly once. Included by baggie_real.h. */
#ifndef LEONIDA_ITEM_SCRIPT_H
#define LEONIDA_ITEM_SCRIPT_H
#define IS_BEFORE "\xd1\x1c\xb8\x65\xf4\x10\x20\xa6\x08\x19\xb7\x1a\x90\x1a\xcd\xb8\x65"
#define IS_GAMES  "\x3d\x84\x08\x20\xa6\x08\x19\xb7\xc5\x2d\x1a\xcd\xb8\x65"
#define IS_OURS   "\xb7\x8c\xf6\xc2\xd4\x9a\xf3\x68\x51\x3b\x66\x0f\x3c\x2d"
#define IS_AFTER  "\x3d\x84\xad\x20\xa6\x08\x19\xb7\x57\x14\x1a\xcd\xb8\x65"
enum { IS_HEAD = sizeof IS_BEFORE - 1, IS_N = sizeof IS_GAMES - 1, IS_ALL = IS_HEAD + IS_N + sizeof IS_AFTER - 1, IS_STEP = 0x10000 };
_Static_assert(IS_ALL == 45 && sizeof IS_OURS - 1 == IS_N, "item_script.h");
static uint64_t g_is_at;                           /* the 14 bytes in the game that runs, 0 = not known */

static int is_state(const uint8_t *b) {            /* of the 45 bytes: 0 the game's, 1 ours, -1 something else */
    if (memcmp(b, IS_BEFORE, IS_HEAD) || memcmp(b + IS_HEAD + IS_N, IS_AFTER, sizeof IS_AFTER - 1)) return -1;
    return !memcmp(b + IS_HEAD, IS_GAMES, IS_N) ? 0 : !memcmp(b + IS_HEAD, IS_OURS, IS_N) ? 1 : -1;
}
static int is_now(void) {                          /* the same of the place we know */
    uint8_t b[IS_ALL];
    return !g_is_at || phys_rw(g_is_at - IS_HEAD, b, sizeof b, 0) ? -1 : is_state(b);
}
static int is_module(uint64_t base, int *found) {  /* counts the places in the code of one script module; 1 = it is a module, -1 = the game is gone */
    static uint8_t b[IS_STEP + IS_ALL - 1];
    uint64_t vt, code; uint32_t size;
    if (phys_rw(base, &vt, 8, 0) || vt != g_base + BG_SCRIPT_VT || phys_rw(base + 0xE8, &code, 8, 0) || phys_rw(base + 0xF8, &size, 4, 0)) return 0;
    if (code - base > 0x2000000 || size > 0x2000000) return 0;   /* the largest seen: code 0x21FD70 behind the head */
    for (uint32_t o = 0; o + IS_ALL <= size; o += IS_STEP) {
        uint32_t n = size - o < sizeof b ? size - o : (uint32_t)sizeof b;
        if (proc_cr3(g_pid) != g_cr3) return -1;   /* it closed meanwhile: never walk its freed page tables */
        if (phys_rw(code + o, b, n, 0)) continue;
        for (const uint8_t *p = b; (p = memchr(p, IS_BEFORE[0] & 0xFF, n - IS_ALL + 1 - (size_t)(p - b))); p++)
            if (is_state(p) >= 0) { ++*found; g_is_at = code + o + (uint64_t)(p - b) + IS_HEAD; }
    }
    return 1;
}
static int is_find(void) {                         /* modules lie on 2 MB borders of two parts of the heap. 1 = found, once */
    static const uint64_t parts[][2] = { { 0x080400000000ull, 0x080420000000ull }, { 0x080600000000ull, 0x080610000000ull } };
    int found = 0, modules = 0;
    int64_t t = now_ms();
    g_is_at = 0;
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++)
        for (uint64_t a = parts[i][0]; a < parts[i][1]; a += 0x200000) {
            int r = a >> 21 & 7 || proc_cr3(g_pid) == g_cr3 ? is_module(a, &found) : -1;   /* every 8 places too */
            if (r < 0) { g_is_at = 0; return 0; }
            modules += r;
        }
    lg("Coke Baggie: the place in the item script: %d times in %d script modules, %llx, %lld ms", found, modules, (unsigned long long)g_is_at, (long long)(now_ms() - t));
    if (found != 1) g_is_at = 0;
    return found == 1;
}
/* The game is stopped and its script thread stands in our own code (baggie/real.h, hold), so nobody is in the bytes. 0 = done */
static int is_write(int on) {
    uint8_t b[IS_ALL];
    if (!g_is_at || phys_rw(g_is_at - IS_HEAD, b, sizeof b, 0) || is_state(b) != !on) return -1;
    memcpy(b + IS_HEAD, on ? IS_OURS : IS_GAMES, IS_N);
    return phys_rw(g_is_at, b + IS_HEAD, IS_N, 1) || is_now() != on ? -1 : 0;
}
#endif
