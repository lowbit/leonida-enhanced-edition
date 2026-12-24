/* bagpic/bagpic.c and bagpic.h: our pictures for the baggie and the two Manifesticks. The game's functions, its memory and the radio's helpers are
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
static int live, moment, writes, filled, bad_texture, write_fails, gone;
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

/* the game's data: its list of files, its items with their pictures, its other records of them */
struct item { uint32_t item, a; uint64_t b[3]; struct pic *list; uint16_t n, c[3]; };
struct pic { uint64_t key, a; uint32_t b, size; };
struct rec { uint32_t item, a[9]; uint64_t model; uint32_t name, b[13]; };
#define NORMAL 0xAB4B056Du
#define INVENT 0x3008C430u
#define NOTNOW 0x88AA32FBu
#define ITEMS  600
static uint8_t fast; static uint16_t many[4096]; static uint64_t *files[4096], *packs[256], pack3[4], keys3[8], parts[4096][8];
static struct item items[ITEMS]; static struct rec recs[ITEMS]; static struct pic pics[ITEMS + 1][3], other_bag[3]; static int nkeys;
static struct { uint8_t a[0x58]; struct rec *recs; uint16_t nrecs; uint8_t b[0x110 - 0x62]; struct item *items; uint16_t n; } db, db2, *the_db;
_Static_assert(offsetof(__typeof__(db), nrecs) == 0x60 && offsetof(__typeof__(db), items) == 0x110 && sizeof(struct rec) == 0x68, "the game's");
enum { AT_VITALITY = 30, AT_CIGS = 300, AT_PURE = 280, AT_BAG = 400, AT_VAPE = 500 };
#define CIGS (&items[AT_CIGS])
#define BAG  (&items[AT_BAG])
static const int WHERE[N] = { AT_BAG, AT_VITALITY, AT_PURE };
#define OURS(i) (&items[WHERE[i]])
#define KEY(i) (0x8877665544332211ull + (uint64_t)(i) * 0x0101000000800001ull)   /* differ in the low 12 bits, too */
#define MODEL(i) (0x1122334455667788ull + (uint64_t)(i) * 0x0101000000800001ull)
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
static int in_recs(uint64_t a) { return a >= (u64)recs && a < (u64)(recs + ITEMS); }
static int things;                                               /* writes into the other records */
static int phys_rw(uint64_t a, void *p, size_t n, int w) {
    assert(!gone);
    if (w) {
        if (write_fails && !--write_fails) return -1;
        if (in_recs(a)) {                                        /* the thing for his hand: only a Manifestick's, only with the notes taken */
            int k = (int)((a - (u64)recs) / sizeof recs[0]), o = (int)((a - (u64)recs) % sizeof recs[0]), i = k == AT_VITALITY ? 1 : 2;
            assert((k == AT_VITALITY || k == AT_PURE) && ((o == 0x28 && n == 8) || (o == 0x30 && n == 4)) && S.item[i].payloads[2] && S.item[i].payload_name); things++;
        } else if (a < g_base || a - g_base >= 0x10000000) {     /* a key: only with that picture ready, the way in open and the notes taken */
            int i = 0; while (i < N && !(a >= (u64)OURS(i)->list && a < (u64)(OURS(i)->list + OURS(i)->n))) i++;
            assert(i < N && n == 8 && !(a & 7) && S.real && S.item[i].texture && (S.item[i].payloads[0] || S.item[i].payloads[1])); writes++;
        }
    }
    memcpy(w ? (void *)at(a) : p, w ? p : (void *)at(a), n);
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
#include "../bagpic.h"
_Static_assert(sizeof(struct state) == sizeof(struct bp_state) && offsetof(struct state, real) == offsetof(struct bp_state, real) && offsetof(struct state, manager) == offsetof(struct bp_state, manager) &&
               offsetof(struct state, runs) == offsetof(struct bp_state, runs) && offsetof(struct state, which) == offsetof(struct bp_state, which) && offsetof(struct state, item) == offsetof(struct bp_state, item) &&
               sizeof(struct shown) == sizeof(struct bp_shown) && offsetof(struct shown, texture) == offsetof(struct bp_shown, texture) && offsetof(struct shown, ui) == offsetof(struct bp_shown, ui) &&
               offsetof(struct shown, asked) == offsetof(struct bp_shown, asked) && offsetof(struct shown, handed) == offsetof(struct bp_shown, handed) && offsetof(struct shown, refused) == offsetof(struct bp_shown, refused) &&
               offsetof(struct shown, payload_name) == offsetof(struct bp_shown, name) && offsetof(struct shown, payloads) == offsetof(struct bp_shown, game) && (int)BP_N == N, "the same");

static struct pic all[ITEMS + 1][3]; static struct rec all_recs[ITEMS]; static uint64_t cigs;
static void hash(int i, uint32_t h) { items[i].item = recs[i].item = h; }
static void game(void) {                                         /* a new start of the game */
    memset(&S, 0, sizeof S); g_pid++; live = 0; images = textures = 0; filled = no_image = bad_texture = write_fails = gone = writes = things = nkeys = moment = 0; wanted = g_cfg[1] = g_own = 1;
    logged[0] = 0; memset(checked, 0, sizeof checked); the_manager = (u64)manager; memset(manager, 0, sizeof manager); memset(image, 0, sizeof image);
    for (int i = 0; i < N; i++) { AT((u64)image[i], 8, u32) = 1; AT((u64)gpu[i], 0x46, u16) = 1; }
    memset(many, 0, sizeof many); fast = 1; pack3[2] = (u64)keys3; packs[3] = pack3;
    for (int i = 0; i < ITEMS; i++) {
        items[i] = (struct item){ .item = (uint32_t)i * 0x300000 + 1, .list = pics[i], .n = 3 }; recs[i] = (struct rec){ .item = items[i].item, .model = MODEL(i), .name = 5000 + (uint32_t)i };
        for (int k = 0; k < 3; k++) pics[i][k] = (struct pic){ KEY(1000 + i * 3 + k), 77, 88, k == 0 ? NOTNOW : k == 1 ? INVENT : NORMAL };
    }
    /* in order, as in the game: Vitality, Pure, cigarettes, baggie, vape */
    for (int i = AT_VITALITY; i < AT_PURE; i++) hash(i, 0x06210773 + (uint32_t)(i - AT_VITALITY) * 0x20000);
    for (int i = AT_PURE; i < AT_CIGS; i++) hash(i, 0x38586BE1 + (uint32_t)(i - AT_PURE) * 0x10000);
    for (int i = AT_CIGS; i < AT_BAG; i++) hash(i, 0x3C9C3511 + (uint32_t)(i - AT_CIGS) * 0x100000);
    for (int i = AT_BAG; i < AT_VAPE; i++) hash(i, 0x86C4F67D + (uint32_t)(i - AT_BAG) * 0x100000);
    for (int i = AT_VAPE; i < ITEMS; i++) hash(i, 0xDBECA8C0 + (uint32_t)(i - AT_VAPE) * 0x100000);
    pics[AT_VITALITY][0].key = pics[AT_PURE][0].key = SHARED; recs[AT_BAG].model = 0; recs[AT_BAG].name = 0;
    file(CIGS->list[2].key); file(CIGS->list[1].key); file(MODEL(AT_VAPE)); file(MODEL(AT_VITALITY)); file(MODEL(AT_PURE));
    memset(&db, 1, sizeof db); db.items = items; db.n = ITEMS; db.recs = recs; db.nrecs = ITEMS; the_db = &db; cigs = CIGS->list[2].key;
    memcpy(all, pics, sizeof all); memcpy(all_recs, recs, sizeof recs);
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
static int recs_same(void) { return !memcmp(all_recs, recs, sizeof recs); }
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
    seconds(5); assert(writes == 6 && images == 3 && textures == 3 && !things && recs_same());
    S.item[1].asked = 1; second(); assert(SAYS(1, "not drawn yet") && strstr(checked[0], "not asked")); S.item[1].handed = 4; second(); assert(strstr(checked[1], "1 drawn;") && strstr(checked[1], "handed over 4 times") && strstr(checked[0], "2 ready"));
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
        game(); seconds(stop); memset(&g_bp, 0, sizeof g_bp); seconds(MADE); assert(images == 3 && textures == 3 && all_mine()); for (i = 0; i < N; i++) assert(AT((u64)gpu[i], 0x46, u16) == 2);
        memset(&g_bp, 0, sizeof g_bp); g_cfg[1] = 0; seconds(2); assert(!g_bp.in && all_mine());   /* started with the option off: writes nothing at all */
        g_cfg[1] = 1; second(); g_cfg[1] = 0; second(); assert(games());
    }
    /* off from the start: not a byte */
    for (i = 0; i < 2; i++) { game(); file(1); if (i) wanted = 0; else g_cfg[1] = 0; seconds(MADE); assert(!live && !S.req && games() && recs_same() && !logged[0] && !things && !writes); }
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
    fast = 0; seconds(2); assert(SAYS(0, "no picture in this copy") && SAYS(2, "no picture in this copy") && all_mine() && recs_same()); fast = 1; second(); assert(strstr(checked[0], "drawn"));
    /* the game closes: no fault, nothing told */
    game(); gone_at_write = 1; logged[0] = 0; second(); assert(gone && g_bp.in >= 0 && !strstr(logged, "could not") && !strstr(logged, "closed")); game(); live = -1; gone = 1; second(); assert(!g_bp.in && !logged[0]);
    /* things that go wrong leave the empty tile as it is, and a picture that was made before stays */
    for (i = 0; i < N; i++) for (int bad = 0; bad < 2; bad++) {
        game(); if (bad) bad_texture = i + 1; else no_image = i + 1;
        seconds(MADE); assert(g_bp.failed && g_bp.which == i && images == i + 1 && textures == i + bad);
        for (int k = 0; k < N; k++) assert(k < i ? mine(k) && checked[k][0] == '2' : own(k) && SAYS(k, "made no texture") && checked[k][0] == '0' && !S.item[k].texture);
    }
    game(); the_manager = 0; seconds(MADE); assert(!images && !g_bp.step && g_bp.in == 1); the_manager = (u64)manager; seconds(MADE); assert(all_mine());
    game(); live = -1; second(); assert(g_bp.in < 0 && !S.req && strstr(logged, "another mod")); for (i = 0; i < N; i++) assert(strstr(checked[i], "0 none: "));
    game(); g_own = 0; second(); assert(!g_bp.in && !live);
    game(); the_db = 0; seconds(MADE); the_db = &db; gone = 1; g_bp.items = 0; assert(strstr(bp_walk((u64)items, ITEMS), "not be read"));   /* the game is gone: its page tables are not used */
    /* the items change, or the game closes, between the first look and the write: nothing is written, and the next look does it */
    for (i = 0; i < 5; i++) {
        game(); seconds(2); the_db = 0; second(); g_bp.failed = 1; the_db = &db; moment = i + 1; second(); assert(!moment && !writes && games() && !S.item[0].payloads[0] && !S.item[0].payloads[1]);
        if (i == 4) { assert(gone && !strstr(logged, "just now")); continue; }
        assert(SAYS(0, "changed just now")); the_db = &db; db.items = items; BAG->list = pics[AT_BAG]; BAG->item = 0x86C4F67D; seconds(2); assert(mine(0));
    }
    /* the thing for his hand: the vape's when a Manifestick's own is not there, at the second look; its own back when it is switched off */
    for (int lost = 1; lost < 4; lost++) {
        game(); if (lost & 1) recs[AT_VITALITY].model = MODEL(900); if (lost & 2) recs[AT_PURE].model = MODEL(901); memcpy(all_recs, recs, sizeof recs);
        seconds(3); assert(recs_same()); second(); seconds(MADE); int n = (lost & 1) + (lost >> 1);
        for (i = 1; i < N; i++) { struct rec *r = &recs[WHERE[i]]; if (lost & i) assert(r->model == MODEL(AT_VAPE) && r->name == 5000 + AT_VAPE && S.item[i].payloads[2] == MODEL(899 + i)); else assert(!memcmp(r, &all_recs[WHERE[i]], sizeof *r)); }
        assert(things == 2 * n && all_mine());
        for (i = 1; i < N; i++) { char t[90]; const char *is = lost & i ? "the vape's model, its own is not in this copy" : "its own model"; sprintf(t, "%s Manifestick, in his hand: %s\n", i == 1 ? "Vitality" : "Pure", is); char *told = strstr(logged, t); assert(told && !strstr(told + 1, t) && strstr(checked[i], is)); }
        assert(!strstr(checked[0], "in his hand"));
        memcpy(recs, all_recs, sizeof recs); seconds(2); assert(things == 4 * n);   /* the game loaded its items again */
        memset(&g_bp, 0, sizeof g_bp); seconds(MADE); assert(things == 4 * n); g_cfg[1] = 0; seconds(3); assert(recs_same() && things == 6 * n && games()); g_cfg[1] = 1; seconds(3); assert(things == 8 * n);
    }
    game(); recs[AT_VITALITY].model = MODEL(900); recs[AT_VAPE].model = MODEL(902); memcpy(all_recs, recs, sizeof recs); seconds(MADE); assert(recs_same() && SAYS(1, "no model in this copy") && SAYS(2, "its own model"));   /* the vape's is not there either */
    game(); recs[AT_VITALITY].model = 0; memcpy(all_recs, recs, sizeof recs); seconds(MADE); assert(recs_same() && all_mine());
    game(); hash(AT_VAPE, 0xDBECA8C1); recs[AT_PURE].model = MODEL(900); memcpy(all_recs, recs, sizeof recs); seconds(MADE); assert(recs_same());
    game(); recs[AT_VITALITY].model = MODEL(900); memcpy(all_recs, recs, sizeof recs); db.recs = 0; seconds(MADE); assert(recs_same() && all_mine()); db.recs = recs; db.nrecs = 0; seconds(2); assert(recs_same()); db.nrecs = ITEMS; seconds(2); assert(!recs_same());
    game(); seconds(MADE); recs[AT_VITALITY].model = MODEL(900); memcpy(all_recs, recs, sizeof recs); for (i = 0; i < 4; i++) { second(); assert(recs_same()); recs[AT_VITALITY].model = MODEL(AT_PURE); second(); recs[AT_VITALITY].model = MODEL(900); }   /* missing at one look only */
    /* its own file comes later: its own model again, also from the next Leonida; the list of files gone for one look changes nothing */
    for (int next = 0; next < 2; next++) {
        game(); recs[AT_PURE].model = MODEL(900); memcpy(all_recs, recs, sizeof recs); seconds(MADE); assert(things == 2); if (next) memset(&g_bp, 0, sizeof g_bp), seconds(MADE);
        logged[0] = 0; for (i = 0; i < 3; i++) { fast = 0; second(); fast = 1; second(); assert(things == 2 && !strstr(logged, "in his hand")); }
        fast = 0; seconds(4); assert(things == 2 && !strstr(logged, "Pure Manifestick, in")); fast = 1; second();
        file(MODEL(900)); second(); assert(things == 2); second(); assert(things == 4 && recs_same() && SAYS(2, "in his hand: its own model")); seconds(5); assert(things == 4); g_cfg[1] = 0; seconds(3); assert(things == 4 && recs_same());
    }
    for (int nth = 1; nth <= 4; nth++) { game(); seconds(MADE); recs[AT_PURE].model = MODEL(900); second(); write_fails = nth; second(); assert(!write_fails); seconds(3); assert(recs[AT_PURE].model == MODEL(AT_VAPE) && recs[AT_PURE].name == 5000 + AT_VAPE); g_cfg[1] = 0; seconds(2); assert(recs[AT_PURE].model == MODEL(900) && recs[AT_PURE].name == 5000 + AT_PURE); }
    puts("ok");
}
