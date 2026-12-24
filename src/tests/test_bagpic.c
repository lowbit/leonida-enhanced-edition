/* bagpic/bagpic.c and bagpic.h: the baggie's picture. The game's functions, its memory and the radio's helpers are stand-ins; the ways in
   (stub.asm) are not compiled here. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include "../bagpic/bagpic.c"
struct state S;
static u32 images, textures; static _Alignas(8) unsigned char manager[0x50], image[0x40], ui[0x70], gpu[0x50]; static int no_image;
u64 make_image(u64 a, u64 b, u64 *size, u64 c, u64 d, u64 e) { assert(a == 1 && b == 1 && *size == 0x8000000080ull && !c && !d && !e); images++; return no_image ? 0 : (u64)image; }
u64 make_texture(u64 i, u64 m) { assert(i == (u64)image && m == (u64)manager && !AT(m, 0x48, u64)); textures++; return (u64)ui; }

#include "data_bagpic.h"
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000, g_cr3 = 5; static int g_own = 1, wanted = 1, g_cfg[2]; static char logged[16384], checked[256];
static int live, moment, writes, filled, bad_texture, write_fails, gone;
static const unsigned char BAGPIC_RGBA[65536] = { 7 };
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
#define lg_step lg
static void check_ran(const char *w, uint32_t n) { (void)w; (void)n; }
static void check_value(const char *w, int ok, const char *f, ...) { va_list v; int n = sprintf(checked, "%s %d ", w, ok); va_start(v, f); vsnprintf(checked + n, sizeof checked - n, f, v); va_end(v); }
static uint64_t proc_cr3(pid_t p) { (void)p; return gone ? 0 : g_cr3; }
static int own_gone(pid_t p) { return !proc_cr3(p); }

/* the game's data: its list of files, its items */
struct item { uint32_t item, a; uint64_t b[3]; struct pic *list; uint16_t n, c[3]; };
struct pic { uint64_t key, a; uint32_t b, size; };
#define NORMAL 0xAB4B056Du
#define INVENT 0x3008C430u
#define ITEMS  600
static uint8_t fast; static uint16_t many[4096]; static uint64_t *files[4096], *packs[256], pack3[4], keys3[8], parts[4096][2];
static struct item items[ITEMS]; static struct pic pics[ITEMS + 1][3], other_bag[3]; static struct { uint8_t a[0x110]; struct item *items; uint16_t n; } db, db2, *the_db; static int nkeys;
#define CIGS (&items[300])
#define BAG  (&items[400])
#define KEY(i) (0x8877665544332211ull + (uint64_t)(i) * 0x0101000000800001ull)   /* differ in the low 12 bits, too */
#define MARKED(k) ((k) ^ 0x1000)
static void file(uint64_t key) { uint32_t i = key & 0xFFF; keys3[nkeys] = key; parts[i][many[i]] = key >> 23 | 3ull << 41 | (uint64_t)nkeys++ << 49; many[i]++; files[i] = parts[i]; }
static uint8_t *at(uint64_t a) {
    uint64_t r = a - g_base;
    if (a < g_base || r >= 0x10000000) return (uint8_t *)a;                /* the game's heap */
    if (r >= 0xE81A000 && r < 0xE81A000 + sizeof S) return (uint8_t *)&S + (r - 0xE81A000);
    if (r == BP_ITEMS) return (uint8_t *)&the_db;
    if (r == BP_FILES_FAST) return &fast;
    if (r >= BP_FILES_N && r < BP_FILES_N + sizeof many) return (uint8_t *)many + (r - BP_FILES_N);
    if (r >= BP_FILES && r < BP_FILES + sizeof files) return (uint8_t *)files + (r - BP_FILES);
    if (r >= BP_PACKS && r < BP_PACKS + sizeof packs) return (uint8_t *)packs + (r - BP_PACKS);
    fprintf(stderr, "no such place %llx\n", (unsigned long long)r); abort();
}
static int phys_rw(uint64_t a, void *p, size_t n, int w) {
    assert(!gone);
    if (w) {
        if (write_fails && !--write_fails) return -1;
        if (a < g_base || a - g_base >= 0x10000000) { assert(n == 8 && !(a & 7) && S.marked && S.texture && S.payloads[0]); writes++; }   /* a key: only with our picture ready, the way in open and the notes taken */
    }
    memcpy(w ? (void *)at(a) : p, w ? p : (void *)at(a), n);
    if (w && a == g_base + 0xE81A008 && moment) {                /* the marked key goes in after all looks and before the items are written */
        if (moment == 1) the_db = &db2; else if (moment == 2) BAG->list = other_bag; else if (moment == 3) BAG->item++; else if (moment == 4) db.items++; else gone = 1;
        moment = 0;
    }
    return 0;
}
static int rc_rd(uint64_t a, void *p, size_t n) { memcpy(p, (void *)a, n); return 0; }
static int rc_wr(uint64_t a, const void *p, size_t n) { memcpy((void *)a, p, n); return 0; }
#define N_LINES(g) (sizeof g / sizeof g[0])
#define live_state(g, n) ((void)(g), live)
static int gone_at_write;
#define live_write(g, n, on) ((void)(g), gone_at_write ? (gone_at_write = 0, gone = 1, -1) : (live = 1, 0))
static uint64_t the_manager;
static uint64_t ic_tm(void) { return the_manager; }
static int ic_fill_with(const char *who, uint64_t i, const uint8_t *px) { assert(strstr(who, "Baggie") && i == (u64)image && px == BAGPIC_RGBA && !textures); filled++; return 0; }
static uint64_t ic_check_tex_of(const char *who, uint64_t i, uint64_t t) { (void)who; return i == (u64)image && t == (u64)ui && !bad_texture ? (u64)gpu : 0; }
static int uc_wanted(void) { return wanted; }
static int cfg_index(const char *n) { assert(!strcmp(n, "Uncensored")); return 1; }
#include "../bagpic.h"
_Static_assert(sizeof(struct state) == sizeof(struct bp_state) && offsetof(struct state, marked) == offsetof(struct bp_state, marked) && offsetof(struct state, image) == offsetof(struct bp_state, image) &&
               offsetof(struct state, texture) == offsetof(struct bp_state, texture) && offsetof(struct state, handed) == offsetof(struct bp_state, handed), "the same");

static void game(void) {                                         /* a new start of the game */
    memset(&S, 0, sizeof S); g_pid++; live = 0; images = textures = 0; filled = no_image = bad_texture = write_fails = gone = writes = nkeys = moment = 0; wanted = g_cfg[1] = g_own = 1;
    logged[0] = checked[0] = 0; the_manager = (u64)manager; memset(manager, 0, sizeof manager); memset(image, 0, sizeof image); AT((u64)image, 8, u32) = 1; AT((u64)gpu, 0x46, u16) = 1;
    memset(many, 0, sizeof many); fast = 1; pack3[2] = (u64)keys3; packs[3] = pack3;
    for (int i = 0; i < ITEMS; i++) {
        items[i] = (struct item){ .item = (uint32_t)i * 0x300000 + 1, .list = pics[i], .n = 3 };
        for (int k = 0; k < 3; k++) pics[i][k] = (struct pic){ KEY(1000 + i * 3 + k), 77, 88, k == 0 ? 0x88AA32FB : k == 1 ? INVENT : NORMAL };
    }
    CIGS->item = 0x3C9C3511; BAG->item = 0x86C4F67D;             /* 300 and 400 of 600: in order */
    for (int i = 301; i < 400; i++) items[i].item = 0x3C9C3511 + (uint32_t)(i - 300) * 0x100000;
    for (int i = 401; i < ITEMS; i++) items[i].item = 0x86C4F67D + (uint32_t)(i - 400) * 0x100000;
    file(CIGS->list[2].key); file(CIGS->list[1].key); memset(db.a, 1, sizeof db.a); db.items = items; db.n = ITEMS; the_db = &db;
}
static struct pic old[3];
static void second(void) { if (S.req & 1) work(); bagpic_tick(); }
static void seconds(int n) { while (n--) second(); }
static int ours(uint64_t key) { return BAG->list[0].key == key && BAG->list[1].key == key && BAG->list[2].key == key; }
static int games(void) { return !memcmp(BAG->list, old, sizeof old); }
#define START() (game(), memcpy(old, BAG->list, sizeof old))
#define SAYS(t) (strstr(logged, t) && strstr(checked, t))

int main(void) {
    static struct pic all[ITEMS + 1][3]; uint64_t cigs;
    /* the whole way: the picture made, then the key in, once, and nothing else touched */
    START(); cigs = CIGS->list[2].key; memcpy(all, pics, sizeof all);
    second(); assert(S.req == 1 && !images && games()); second(); assert(images == 1 && filled == 1 && S.req == 3 && AT((u64)image, 8, u32) == 2);
    AT((u64)manager, 0x48, u64) = 5; second(); assert(!textures && S.req == 3 && strstr(checked, "not made yet")); AT((u64)manager, 0x48, u64) = 0;   /* another thread makes textures now: not asked */
    assert(games() && !S.marked && !writes);
    second(); assert(textures == 1 && S.texture == (u64)gpu && AT((u64)gpu, 0x46, u16) == 2);
    assert(S.marked == MARKED(cigs) && ours(MARKED(cigs)) && writes == 3 && SAYS("not asked for it yet") && strstr(checked, "picture 2 "));
    for (int k = 0; k < 3; k++) { all[400][k].key = MARKED(cigs); } assert(!memcmp(all, pics, sizeof all));
    seconds(5); assert(!strstr(strstr(logged, "keys changed") + 1, "keys changed") && writes == 3 && images == 1 && textures == 1);
    S.asked = 1; second(); assert(SAYS("not drawn yet")); S.handed = 4; second(); assert(SAYS("drawn;") || strstr(checked, "picture 1 drawn")); assert(strstr(checked, "handed over 4 times"));
    /* switched off while it runs, and on again */
    g_cfg[1] = 0; second(); assert(games() && S.marked == MARKED(cigs) && SAYS("Uncensored is off")); seconds(3); assert(writes == 6); g_cfg[1] = 1; second(); assert(ours(MARKED(cigs)));
    /* the game loads the items again: at the same place, at another one, with more of them */
    memcpy(BAG->list, old, sizeof old); second(); assert(ours(MARKED(cigs)));
    memcpy(other_bag, old, sizeof old); BAG->list = other_bag; second(); assert(ours(MARKED(cigs))); wanted = 0; second(); assert(games()); wanted = 1; second(); assert(ours(MARKED(cigs)));
    the_db = 0; second(); assert(SAYS("not loaded")); the_db = &db; second(); assert(strstr(checked, "drawn"));
    BAG->list = items[10].list; seconds(2); assert(SAYS("same pictures") && items[10].list[0].key != MARKED(cigs)); BAG->list = other_bag; second();   /* moved to those of another item */
    memcpy(other_bag, old, sizeof old); db.n--; second(); assert(ours(MARKED(cigs)));
    /* the texture is gone: the game's own keys back, for good */
    S.refused = 1; second(); assert(games() && SAYS("GONE") && strstr(checked, "picture 0 ")); seconds(3); assert(games());
    /* the next Leonida in the same game goes on, wherever the last one was, and still knows the game's own keys */
    for (int stop = 1; stop < 6; stop++) {
        START(); seconds(stop); memset(&g_bp, 0, sizeof g_bp); seconds(6); assert(images == 1 && textures == 1 && AT((u64)gpu, 0x46, u16) == 2 && ours(MARKED(cigs)));
        memset(&g_bp, 0, sizeof g_bp); g_cfg[1] = 0; seconds(2); assert(!g_bp.in && ours(MARKED(cigs)));   /* started with the option off: writes nothing at all */
        g_cfg[1] = 1; second(); g_cfg[1] = 0; second(); assert(games());
    }
    /* off from the start: not a byte */
    for (int i = 0; i < 2; i++) { START(); if (i) wanted = 0; else g_cfg[1] = 0; seconds(6); assert(!live && !S.req && games() && !logged[0]); }
    /* the size the wheel takes first, of a file that is there */
    START(); CIGS->list[2].key = KEY(7); seconds(6); assert(S.marked == MARKED(CIGS->list[1].key)); START(); CIGS->list[2].size = 5; seconds(6); assert(S.marked == MARKED(CIGS->list[1].key));
    /* cases in which the record stays as it is */
#define STAYS(what, why) do { START(); what; memcpy(old, BAG->list, sizeof old); seconds(7); assert(games() && !writes && S.texture && g_bp.step == 3 && SAYS(why)); } while (0)
    STAYS(file(BAG->list[1].key), "own picture");
    STAYS(CIGS->list[2].key = KEY(7); CIGS->list[1].key = KEY(8), "no picture in this copy");
    STAYS(fast = 0, "no picture in this copy");
    STAYS(keys3[0] ^= 1ull << 40; keys3[1] ^= 1ull << 40, "no picture in this copy");
    STAYS(BAG->n = 0, "has no pictures");
    STAYS(BAG->item++, "no record of the baggie");
    STAYS(CIGS->item++, "no record of the cigarettes");
    STAYS(BAG->n = 9, "not as we know it");
    STAYS(CIGS->n = 9, "could not be read");
    STAYS(items[500].item = 5, "not in the order");
    STAYS(items[500].item = items[499].item, "not in the order");
    STAYS(items[500].list = BAG->list, "same pictures"); assert(strstr(logged, "item 8d04f67d has"));
    STAYS(items[3].list = BAG->list + 2; items[3].n = 1, "same pictures");
    STAYS(items[3].list = BAG->list - 2, "same pictures");
    STAYS(db.n = 0, "not loaded");
    START(); BAG->list = 0; seconds(7); assert(!writes && SAYS("has no pictures"));
    START(); items[3].list = BAG->list + 3; items[4].list = BAG->list - 3; items[5].list = BAG->list; items[5].n = 0; seconds(6); assert(ours(MARKED(cigs)));   /* neighbours are no trouble */
    /* the cigarettes change later: the first marked key is the only one there ever is */
    START(); seconds(6); CIGS->list[2].key = KEY(7); memcpy(BAG->list, old, sizeof old); seconds(3); assert(games() && S.marked == MARKED(cigs) && SAYS("another picture than before"));
    /* a write that fails is tried again */
    for (int nth = 1; nth <= 5; nth++) {                         /* the marked key, the notes, three keys */
        START(); the_db = 0; seconds(6); assert(g_bp.step == 3 && SAYS("not loaded")); the_db = &db; write_fails = nth; second(); assert(!write_fails && strstr(checked, "could not be written") && writes == (nth > 2 ? nth - 3 : 0));
        second(); assert(ours(MARKED(cigs)) && writes == 3); g_cfg[1] = 0; second(); assert(games());
    }
    /* the list of files without the cigarettes for one look, at a load: nothing is told and nothing changes; twice in a row it is told */
    START(); seconds(6); S.asked = S.handed = 1; second(); logged[0] = 0; uint64_t file_key = keys3[0];
    for (int i = 0; i < 3; i++) { fast = 0; second(); assert(!logged[0] && strstr(checked, "drawn")); fast = 1; second(); assert(!logged[0] && strstr(checked, "drawn") && ours(MARKED(cigs))); }
    fast = 0; seconds(2); assert(SAYS("no picture in this copy") && ours(MARKED(cigs))); fast = 1; second(); assert(strstr(checked, "drawn") && keys3[0] == file_key);
    /* the game closes: no fault, nothing told */
    START(); gone_at_write = 1; logged[0] = 0; second(); assert(gone && g_bp.in >= 0 && !strstr(logged, "could not") && !strstr(logged, "closed")); START(); live = -1; gone = 1; second(); assert(!g_bp.in && !logged[0]);
    /* things that go wrong leave the empty tile as it is */
    START(); no_image = 1; seconds(6); assert(g_bp.in < 0 && games() && !S.marked && !textures);
    START(); bad_texture = 1; seconds(6); assert(g_bp.in < 0 && !S.texture && !S.marked && games());
    START(); the_manager = 0; seconds(6); assert(!images && !g_bp.step && g_bp.in == 1); the_manager = (u64)manager; seconds(5); assert(g_bp.step == 3);
    START(); live = -1; second(); assert(g_bp.in < 0 && !S.req && strstr(logged, "another mod"));
    START(); g_own = 0; second(); assert(!g_bp.in && !live);
    START(); the_db = 0; seconds(6); the_db = &db; gone = 1; g_bp.items = 0; struct bp_item b; assert(strstr(bp_walk((u64)items, ITEMS, &b), "not be read"));   /* the game is gone: its page tables are not used */
    /* the items change, or the game closes, between the first look and the write: nothing is written, and the next look does it */
    for (int i = 0; i < 5; i++) {
        START(); the_db = 0; seconds(6); the_db = &db; moment = i + 1; second(); assert(!moment && !writes && games() && !S.payloads[0]);
        if (i == 4) { assert(gone && !strstr(logged, "just now")); continue; }
        assert(SAYS("changed just now")); the_db = &db; db.items = items; BAG->list = pics[400]; BAG->item = 0x86C4F67D; seconds(2); assert(ours(MARKED(cigs)));
    }
    puts("ok");
}
