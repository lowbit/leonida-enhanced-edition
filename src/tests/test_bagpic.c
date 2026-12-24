/* bagpic/bagpic.c, own_pic.h and bagpic.h: our pictures for the baggie and the two Manifesticks. The game's functions, its memory and the radio's helpers are
   stand-ins; the ways in (stub.asm) are not compiled here. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#define ITEMS GAME_CODE_ITEMS
#include "../bagpic/bagpic.c"
#undef ITEMS
#define N GAME_CODE_ITEMS
struct state S;
static int images, textures; static _Alignas(8) unsigned char manager[0x50], image[N][0x40], ui[N][0x70], gpu[N][0x50]; static int no_image;   /* no_image: the n-th is refused */
u64 make_image(u64 a, u64 b, u64 *size, u64 c, u64 d, u64 e) { assert(a == 1 && b == 1 && *size == 0x8000000080ull && !c && !d && !e && images < N); images++; return no_image == images ? 0 : (u64)image[images - 1]; }
u64 make_texture(u64 i, u64 m) { assert(textures < images && i == (u64)image[textures] && m == (u64)manager && !AT(m, 0x48, u64)); return (u64)ui[textures++]; }

#include "data_bagpic.h"
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000, g_cr3 = 5; static int g_own = 1, wanted = 1, g_cfg[2]; static char logged[32768], checked[N][256];
static int live, moment, writes, filled, bad_texture, write_fails, gone; static const volatile void *last_write;   /* the game closes right after this is written */
static const unsigned char BAGPIC_BAGGIE[65536] = { 7 }, BAGPIC_VITALITY[65536] = { 8 }, BAGPIC_PURE[65536] = { 9 };
static const unsigned char *const PIXELS[N] = { BAGPIC_BAGGIE, BAGPIC_VITALITY, BAGPIC_PURE };
static const char *const NAMES[N] = { "Coke Baggie picture", "Vitality Manifestick picture", "Pure Manifestick picture" };
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
#define lg_step lg
static int who(const char *w) { for (int i = 0; i < N; i++) if (!strcmp(w, NAMES[i])) return i; abort(); }
static void check_ran(const char *w, uint32_t n) { assert(!who(w)); (void)n; }
static void check_value(const char *w, int ok, const char *f, ...) { va_list v; char *c = checked[who(w)]; int n = sprintf(c, "%d ", ok); va_start(v, f); vsnprintf(c + n, sizeof checked[0] - n, f, v); va_end(v); }
static uint64_t proc_cr3(pid_t p) { (void)p; return gone ? 0 : g_cr3; }
static int own_gone(pid_t p) { return !proc_cr3(p); }

/* the game's data: its list of files, its items with their pictures */
struct item { uint32_t item, a; uint64_t b[3]; struct pic *list; uint16_t n, c[3]; };
struct pic { uint64_t key, a; uint32_t b, size; };
#define NORMAL 0xAB4B056Du
#define INVENT 0x3008C430u
#define NOTNOW 0x88AA32FBu
#define ITEMS  600
static uint8_t fast; static uint16_t many[4096]; static uint64_t *files[4096], *packs[256], pack3[4], keys3[8], parts[4096][8];
static struct item items[ITEMS]; static struct pic pics[ITEMS + 1][3], other_bag[3]; static int nkeys;
static struct { uint8_t a[0x110]; struct item *items; uint16_t n; } db, db2, *the_db;
_Static_assert(offsetof(__typeof__(db), items) == 0x110, "the game's");
enum { AT_VITALITY = 30, AT_CIGS = 300, AT_PURE = 280, AT_BAG = 400 };
#define CIGS (&items[AT_CIGS])
#define BAG  (&items[AT_BAG])
static const int WHERE[N] = { AT_BAG, AT_VITALITY, AT_PURE };
#define OURS(i) (&items[WHERE[i]])
#define KEY(i) (0x8877665544332211ull + (uint64_t)(i) * 0x0101000000800001ull)   /* differ in the low 12 bits, too */
#define MARKED(k, i) ((k) ^ 0x1000ull << (i))
#define SHARED KEY(5000)                                         /* both Manifesticks: the key of the size for "not now" */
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
        if (a < g_base || a - g_base >= 0x10000000) {            /* a key: only with that picture ready, the way in open and the notes taken */
            int i = 0; while (i < N && !(a >= (u64)OURS(i)->list && a < (u64)(OURS(i)->list + OURS(i)->n))) i++;
            assert(i < N && n == 8 && !(a & 7) && S.real && S.item[i].texture && (S.item[i].payloads[0] || S.item[i].payloads[1])); writes++;
        }
    }
    memcpy(w ? (void *)at(a) : p, w ? p : (void *)at(a), n);
    if (w && at(a) == last_write) { last_write = 0; gone = 1; }
    if (w && a == g_base + 0xE81A008 && moment) {                /* the key goes in after all looks and before the items are written */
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
static int ic_fill_with(const char *w, uint64_t im, const uint8_t *px) { int i = who(w); assert(im == (u64)image[i] && px == PIXELS[i] && textures == i && filled == i); filled++; return 0; }
static uint64_t ic_check_tex_of(const char *w, uint64_t im, uint64_t t) { int i = who(w); return im == (u64)image[i] && t == (u64)ui[i] && bad_texture != i + 1 ? (u64)gpu[i] : 0; }
static int uc_wanted(void) { return wanted; }
static int cfg_index(const char *n) { assert(!strcmp(n, "Uncensored")); return 1; }
#include "../own_pic.h"
#include "../bagpic.h"
#define NEXT_LEONIDA() (memset(&g_bp, 0, sizeof g_bp), memset(&g_pic, 0, sizeof g_pic))
_Static_assert(sizeof(struct state) == sizeof(struct bp_state) && offsetof(struct state, real) == offsetof(struct bp_state, real) && offsetof(struct state, manager) == offsetof(struct bp_state, manager) &&
               offsetof(struct state, runs) == offsetof(struct bp_state, runs) && offsetof(struct state, which) == offsetof(struct bp_state, which) && offsetof(struct state, item) == offsetof(struct bp_state, item) &&
               sizeof(struct shown) == sizeof(struct bp_shown) && offsetof(struct shown, texture) == offsetof(struct bp_shown, texture) && offsetof(struct shown, ui) == offsetof(struct bp_shown, ui) &&
               offsetof(struct shown, asked) == offsetof(struct bp_shown, asked) && offsetof(struct shown, handed) == offsetof(struct bp_shown, handed) && offsetof(struct shown, refused) == offsetof(struct bp_shown, refused) &&
               offsetof(struct shown, payloads) == offsetof(struct bp_shown, game) && (int)BP_N == N, "the same");

static struct pic all[ITEMS + 1][3]; static uint64_t cigs;
static void hash(int i, uint32_t h) { items[i].item = h; }
static void game(void) {                                         /* a new start of the game */
    memset(&S, 0, sizeof S); g_pid++; live = 0; images = textures = 0; filled = no_image = bad_texture = write_fails = gone = writes = nkeys = moment = 0; wanted = g_cfg[1] = g_own = 1;
    logged[0] = 0; memset(checked, 0, sizeof checked); the_manager = (u64)manager; memset(manager, 0, sizeof manager); memset(image, 0, sizeof image);
    for (int i = 0; i < N; i++) { AT((u64)image[i], 8, u32) = 1; AT((u64)gpu[i], 0x46, u16) = 1; }
    memset(many, 0, sizeof many); fast = 1; pack3[2] = (u64)keys3; packs[3] = pack3;
    for (int i = 0; i < ITEMS; i++) {
        items[i] = (struct item){ .item = (uint32_t)i * 0x300000 + 1, .list = pics[i], .n = 3 };
        for (int k = 0; k < 3; k++) pics[i][k] = (struct pic){ KEY(1000 + i * 3 + k), 77, 88, k == 0 ? NOTNOW : k == 1 ? INVENT : NORMAL };
    }
    /* in order, as in the game: Vitality, Pure, cigarettes, baggie */
    for (int i = AT_VITALITY; i < AT_PURE; i++) hash(i, 0x06210773 + (uint32_t)(i - AT_VITALITY) * 0x20000);
    for (int i = AT_PURE; i < AT_CIGS; i++) hash(i, 0x38586BE1 + (uint32_t)(i - AT_PURE) * 0x10000);
    for (int i = AT_CIGS; i < AT_BAG; i++) hash(i, 0x3C9C3511 + (uint32_t)(i - AT_CIGS) * 0x100000);
    for (int i = AT_BAG; i < ITEMS; i++) hash(i, 0x86C4F67D + (uint32_t)(i - AT_BAG) * 0x100000);
    pics[AT_VITALITY][0].key = pics[AT_PURE][0].key = SHARED;
    file(CIGS->list[2].key); file(CIGS->list[1].key);
    memset(&db, 1, sizeof db); db.items = items; db.n = ITEMS; the_db = &db; cigs = CIGS->list[2].key;
    memcpy(all, pics, sizeof all);
}
static void second(void) { if (S.req & 1) work(); bagpic_tick(); }
static void seconds(int n) { while (n--) second(); }
#define MADE 16                                                  /* seconds after which every picture is made and in */
/* the item's record holds our key where the wheel looks, and the game's own where it does not; or the game's own only */
static int ours(int i, const struct pic *o) { const struct pic *p = OURS(i)->list; uint64_t k = MARKED(cigs, i); return p[0].key == o[0].key && p[1].key == k && p[2].key == k; }
static int mine(int i) { return ours(i, all[WHERE[i]]); }
static int all_mine(void) { return mine(0) && mine(1) && mine(2); }
static int own(int i) { return !memcmp(OURS(i)->list, all[WHERE[i]], sizeof all[0]); }
static int games(void) { return !memcmp(all, pics, sizeof all); }
#define SAYS(i, t) (strstr(logged, t) && strstr(checked[i], t))

int main(void) {
    int i;
    /* the whole way: one picture after another, each item's keys as soon as its picture is ready, and nothing else touched */
    game(); second(); assert(S.req == 1 && !images && games()); second(); assert(images == 1 && filled == 1 && S.req == 3 && AT((u64)image[0], 8, u32) == 2);
    AT((u64)manager, 0x48, u64) = 5; second(); assert(!textures && S.req == 3 && strstr(checked[0], "not made yet")); AT((u64)manager, 0x48, u64) = 0;   /* another thread makes textures now: not asked */
    assert(games() && !S.real && !writes);
    second(); assert(textures == 1 && S.item[0].texture == (u64)gpu[0] && AT((u64)gpu[0], 0x46, u16) == 2);
    assert(S.real == cigs && mine(0) && own(1) && own(2) && writes == 2 && SAYS(0, "not asked for it yet") && SAYS(1, "not made yet") && SAYS(2, "not made yet"));
    seconds(3); assert(textures == 2 && mine(0) && mine(1) && own(2) && writes == 4); seconds(3); assert(textures == 3 && all_mine() && writes == 6 && images == 3);
    for (i = 0; i < N; i++) { assert(AT((u64)gpu[i], 0x46, u16) == 2 && AT((u64)image[i], 8, u32) == 2 && SAYS(i, "not asked for it yet")); for (int k = 1; k < 3; k++) all[WHERE[i]][k].key = MARKED(cigs, i); }
    assert(games() && OURS(1)->list[0].key == SHARED && OURS(2)->list[0].key == SHARED && MARKED(cigs, 0) != MARKED(cigs, 1) && MARKED(cigs, 1) != MARKED(cigs, 2));
    seconds(5); assert(writes == 6 && images == 3 && textures == 3);
    S.item[1].asked = 1; second(); assert(SAYS(1, "not drawn yet") && strstr(checked[0], "not asked")); S.item[1].handed = 4; second(); assert(strstr(checked[1], "1 drawn;") && strstr(checked[1], "handed over 4 times") && strstr(checked[0], "2 ready"));
    /* between the looks: a step in every turn in which the game drew something, and the item's key at once; a turn without a drawn picture changes nothing */
    game(); bagpic_soon(); assert(!live && !S.req); second(); assert(S.req == 1); for (i = 0; i < 40; i++) bagpic_soon(); assert(S.req == 1 && !images && !writes);
    for (i = 0; i < 6; i++) { assert(S.req == (i & 1 ? 3u : 1u) && (int)S.which == i / 2); work(); bagpic_soon(); for (int k = 0; k < N; k++) assert(k < (i + 1) / 2 ? mine(k) : own(k)); }
    assert(all_mine() && images == 3 && textures == 3 && writes == 6 && g_bp.which == N); struct state made = S; for (i = 0; i < 5; i++) bagpic_soon(); assert(!memcmp(&made, &S, sizeof S) && writes == 6); second(); assert(all_mine() && writes == 6);
    game(); second(); work(); { struct state was = S; g_own = 0; bagpic_soon(); g_own = 1; g_pid++; bagpic_soon(); g_pid--; gone = 1; bagpic_soon(); gone = 0; assert(!memcmp(&was, &S, sizeof S) && !filled); } bagpic_soon(); assert(filled == 1);
    game(); g_cfg[1] = 0; second(); bagpic_soon(); assert(g_bp.pid == g_pid && !live && !S.req); game(); live = -1; second(); bagpic_soon(); assert(g_bp.in < 0 && !S.req);   /* our code is not in: nothing is asked of it */
    game(); no_image = 1; second(); work(); bagpic_soon(); assert(g_bp.failed && !g_bp.which); { struct state was = S; for (i = 0; i < 5; i++) bagpic_soon(); assert(!memcmp(&was, &S, sizeof S)); }
    /* the game closes with the last step of a picture: its page tables are not used any more */
    for (int k = 0; k < N; k++) { game(); second(); last_write = &S.item[k].texture; for (i = 0; !gone && i < 9; i++) { work(); bagpic_soon(); } assert(gone && !last_write && g_bp.which == k + 1 && writes == 2 * k && own(k)); }
    /* switched off while it runs, and on again */
    game(); seconds(MADE); assert(all_mine()); g_cfg[1] = 0; second(); assert(games() && S.real == cigs); for (i = 0; i < N; i++) assert(SAYS(i, "Uncensored is off")); seconds(3); assert(writes == 12); g_cfg[1] = 1; second(); assert(all_mine());
    /* the game loads the items again: at the same place, at another one, with more of them */
    memcpy(pics, all, sizeof all); second(); assert(all_mine());
    memcpy(other_bag, all[AT_BAG], sizeof other_bag); BAG->list = other_bag; second(); assert(all_mine()); wanted = 0; second(); assert(own(0) && own(1) && own(2)); wanted = 1; second(); assert(all_mine());
    the_db = 0; second(); for (i = 0; i < N; i++) assert(SAYS(i, "not loaded")); the_db = &db; second(); assert(strstr(checked[2], "not asked"));
    BAG->list = items[10].list; seconds(2); assert(SAYS(0, "same pictures") && items[10].list[2].key == all[10][2].key && mine(1) && mine(2)); BAG->list = other_bag; second();   /* moved to those of another item */
    memcpy(other_bag, all[AT_BAG], sizeof other_bag); db.n--; second(); assert(all_mine());
    /* one texture is gone: that item gets the game's own keys back, for good, the others keep ours */
    for (i = 0; i < N; i++) {
        game(); seconds(MADE); S.item[i].refused = 1; second(); assert(own(i) && SAYS(i, "GONE") && checked[i][0] == '0'); seconds(3);
        for (int k = 0; k < N; k++) assert(k == i ? own(k) : mine(k) && checked[k][0] == '2');
    }
    /* the next Leonida in the same game goes on, wherever the last one was, and still knows the game's own keys */
    for (int stop = 1; stop < MADE; stop++) {
        game(); seconds(stop); NEXT_LEONIDA(); seconds(MADE); assert(images == 3 && textures == 3 && all_mine()); for (i = 0; i < N; i++) assert(AT((u64)gpu[i], 0x46, u16) == 2);
        NEXT_LEONIDA(); g_cfg[1] = 0; seconds(2); assert(!g_bp.in && all_mine());   /* started with the option off: writes nothing at all */
        g_cfg[1] = 1; second(); g_cfg[1] = 0; second(); assert(games());
    }
    /* the Leonida before this one asked for one picture, and the game has not taken it; this one begins with another: it waits, or the game would make it for that one */
    for (int asked = 1; asked < 4; asked += 2) {
        game(); second(); if (asked == 3) second();
        assert(S.req == (u32)asked && S.which == 0); NEXT_LEONIDA(); g_pic.pid = g_pid; struct state was = S;
        for (i = 0; i < 3; i++) assert(!pic_make((const struct bp_state *)&S, 1, NAMES[1], PIXELS[1]) && !g_pic.step && !memcmp(&was, &S, sizeof S));
        work(); assert(S.req == (u32)asked + 1); assert(!pic_make((const struct bp_state *)&S, 1, NAMES[1], PIXELS[1]) && g_pic.step == 1 && S.which == 1 && S.req == 1);   /* taken: now */
    }
    /* a Leonida ended, or a write failed, at any point of a new request: the next one makes all of them */
    for (int nth = 1; nth <= 6; nth++) {
        game(); while (!S.item[0].texture) second(); assert(S.req == 4 && S.done == 3);
        write_fails = nth; second(); assert(nth > 5 || (!write_fails && g_bp.failed && !(S.req & 1))); write_fails = 0; NEXT_LEONIDA(); seconds(MADE); assert(all_mine() && images == 3 && textures == 3);
    }
    /* off from the start: not a byte */
    for (i = 0; i < 2; i++) { game(); file(1); if (i) wanted = 0; else g_cfg[1] = 0; seconds(MADE); assert(!live && !S.req && games() && !logged[0] && !writes); }
    /* the size the wheel takes first, of a file that is there */
    game(); CIGS->list[2].key = KEY(7); cigs = CIGS->list[1].key; seconds(MADE); assert(S.real == cigs && all_mine()); game(); CIGS->list[2].size = 5; cigs = CIGS->list[1].key; seconds(MADE); assert(S.real == cigs && all_mine());
    /* as in this copy of the game: the baggie has one picture; a Manifestick two, of which the wheel takes one; and the other order of them */
    game(); BAG->n = 1; BAG->list[0].size = NORMAL; for (i = 1; i < N; i++) { OURS(i)->n = 2; OURS(i)->list[1].size = NORMAL; } memcpy(all, pics, sizeof all); seconds(MADE);
    assert(BAG->list[0].key == MARKED(cigs, 0) && writes == 3); for (i = 1; i < N; i++) assert(OURS(i)->list[0].key == SHARED && OURS(i)->list[1].key == MARKED(cigs, i)); g_cfg[1] = 0; second(); assert(games());
    game(); OURS(1)->n = 2; OURS(1)->list[0].size = NORMAL; OURS(1)->list[1].size = NOTNOW; seconds(MADE); assert(OURS(1)->list[0].key == MARKED(cigs, 1) && OURS(1)->list[1].key == all[AT_VITALITY][1].key);
    /* cases in which one record stays as it is, and the others get theirs */
#define STAYS(i, what, why) do { game(); what; memcpy(all, pics, sizeof all); seconds(MADE); for (int k = 0; k < N; k++) assert(k == (i) ? own(k) && SAYS(k, why) : mine(k)); } while (0)
    for (i = 0; i < N; i++) {
        STAYS(i, file(OURS(i)->list[1].key), "its own picture");
        STAYS(i, file(OURS(i)->list[2].key), "its own picture");
        STAYS(i, OURS(i)->n = 0, "has no pictures");
        STAYS(i, OURS(i)->n = 9, "not as we know it");
        STAYS(i, OURS(i)->list[1].size = OURS(i)->list[2].size = 5, "no picture of a size");
        STAYS(i, items[550].list = OURS(i)->list, "same pictures"); char t[40]; sprintf(t, "item %08x has", items[550].item); assert(strstr(logged, t));
        STAYS(i, items[3].list = OURS(i)->list + 2; items[3].n = 1, "same pictures");
        STAYS(i, items[3].list = OURS(i)->list - 2, "same pictures");
        game(); OURS(i)->item++; seconds(MADE); assert(own(i) && SAYS(i, "no record of it")); for (int k = 0; k < N; k++) assert(k == i || mine(k));
        game(); struct pic *was = OURS(i)->list; OURS(i)->list = 0; seconds(MADE); assert(SAYS(i, "has no pictures") && games() == 0); OURS(i)->list = was; for (int k = 0; k < N; k++) assert(k == i ? own(k) : mine(k));
        seconds(2); assert(mine(i));                             /* it has come back: walked through again */
        game(); items[3].list = OURS(i)->list + 3; items[4].list = OURS(i)->list - 3; items[5].list = OURS(i)->list; items[5].n = 0; seconds(MADE); assert(all_mine());   /* neighbours are no trouble */
    }
    /* two of ours with one list: neither */
    game(); OURS(2)->list = OURS(1)->list; seconds(MADE); assert(own(1) && mine(0) && SAYS(1, "same pictures") && SAYS(2, "same pictures"));
    /* cases in which all stay */
#define ALL_STAY(what, why) do { game(); what; memcpy(all, pics, sizeof all); seconds(MADE); assert(games() && !writes && S.item[2].texture && g_bp.which == N); for (int k = 0; k < N; k++) assert(SAYS(k, why)); } while (0)
    ALL_STAY(CIGS->list[2].key = KEY(7); CIGS->list[1].key = KEY(8), "no picture in this copy");
    ALL_STAY(fast = 0, "no picture in this copy");
    ALL_STAY(keys3[0] ^= 1ull << 40; keys3[1] ^= 1ull << 40, "no picture in this copy");
    ALL_STAY(CIGS->item++, "no record of the cigarettes");
    ALL_STAY(CIGS->n = 9, "could not be read");
    ALL_STAY(items[500].item = 5, "not in the order");
    ALL_STAY(items[500].item = items[499].item, "not in the order");
    ALL_STAY(db.n = 0, "not loaded");
    /* the cigarettes change later: the first key is the only one there ever is */
    game(); seconds(MADE); CIGS->list[2].key = KEY(7); memcpy(BAG->list, all[AT_BAG], sizeof all[0]); seconds(3); assert(own(0) && S.real == cigs && SAYS(0, "another picture than before"));
    /* a write that fails is tried again */
    for (int nth = 1; nth <= 4; nth++) {                         /* our key, the notes, two keys: the baggie's, the first */
        game(); seconds(2); the_db = 0; second(); assert(g_bp.which == 1 && SAYS(0, "not loaded")); g_bp.failed = 1; the_db = &db; write_fails = nth; second();
        assert(!write_fails && strstr(checked[0], "could not be written") && writes == (nth > 2 ? nth - 3 : 0)); second(); assert(mine(0) && writes == 2); g_cfg[1] = 0; second(); assert(games());
    }
    /* the list of files without the cigarettes for one look, at a load: nothing is told and nothing changes; twice in a row it is told */
    game(); seconds(MADE); for (i = 0; i < N; i++) S.item[i].asked = S.item[i].handed = 1; second(); logged[0] = 0;
    for (i = 0; i < 3; i++) { fast = 0; second(); assert(!logged[0] && strstr(checked[0], "drawn")); fast = 1; second(); assert(!logged[0] && strstr(checked[2], "drawn") && all_mine()); }
    fast = 0; seconds(2); assert(SAYS(0, "no picture in this copy") && SAYS(2, "no picture in this copy") && all_mine()); fast = 1; second(); assert(strstr(checked[0], "drawn"));
    /* the game closes: no fault, nothing told */
    game(); gone_at_write = 1; logged[0] = 0; second(); assert(gone && g_bp.in >= 0 && !strstr(logged, "could not") && !strstr(logged, "closed")); game(); live = -1; gone = 1; second(); assert(!g_bp.in && !logged[0]);
    /* things that go wrong leave the empty tile as it is, and a picture that was made before stays */
    for (i = 0; i < N; i++) for (int bad = 0; bad < 2; bad++) {
        game(); if (bad) bad_texture = i + 1; else no_image = i + 1;
        seconds(MADE); assert(g_bp.failed && g_bp.which == i && images == i + 1 && textures == i + bad);
        for (int k = 0; k < N; k++) assert(k < i ? mine(k) && checked[k][0] == '2' : own(k) && SAYS(k, "made no texture") && checked[k][0] == '0' && !S.item[k].texture);
    }
    game(); the_manager = 0; seconds(MADE); assert(!images && !g_pic.step && g_bp.in == 1); the_manager = (u64)manager; seconds(MADE); assert(all_mine());
    game(); live = -1; second(); assert(g_bp.in < 0 && !S.req && strstr(logged, "another mod")); for (i = 0; i < N; i++) assert(strstr(checked[i], "0 none: "));
    game(); g_own = 0; second(); assert(!g_bp.in && !live);
    game(); the_db = 0; seconds(MADE); the_db = &db; gone = 1; g_bp.items = 0; assert(strstr(bp_walk((u64)items, ITEMS), "not be read"));   /* the game is gone: its page tables are not used */
    /* the items change, or the game closes, between the first look and the write: nothing is written, and the next look does it */
    for (i = 0; i < 5; i++) {
        game(); seconds(2); the_db = 0; second(); g_bp.failed = 1; the_db = &db; moment = i + 1; second(); assert(!moment && !writes && games() && !S.item[0].payloads[0] && !S.item[0].payloads[1]);
        if (i == 4) { assert(gone && !strstr(logged, "just now")); continue; }
        assert(SAYS(0, "changed just now")); the_db = &db; db.items = items; BAG->list = pics[AT_BAG]; BAG->item = 0x86C4F67D; seconds(2); assert(mine(0));
    }
    puts("ok");
}
