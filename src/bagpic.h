/* Uncensored, the Coke Baggie's picture: the payload's side of bagpic/bagpic.c. uncensored.h calls bagpic_tick once a second while the
   game shows the items (region word without its two bits); that call is all the option knows of it. Included by vipatch.c, after the
   radio's own picture, whose functions it uses for its texture. */
#ifndef LEONIDA_BAGPIC_H
#define LEONIDA_BAGPIC_H
#include "data_bagpic.h"

#define BP_MARK 0x1000ull                          /* bagpic/stub.asm MARK: the game's list of files does not look at this bit of a key */
#define BP_S    0xE81A000u
#define BP_BAG  0x86C4F67Du
#define BP_CIGS 0x3C9C3511u
#define BP_PICS 8                                  /* an item with more pictures is not what we know */
struct bp_state {                                  /* bagpic/bagpic.c struct state */
    uint32_t req, done;
    uint64_t marked, image, manager, ui, texture;
    uint32_t runs, asked, handed, refused;
    uint64_t list, ours, game[BP_PICS]; uint32_t n, unused;   /* only the payload's: the baggie's pictures it changed, the key it put there, the game's own ones */
};
_Static_assert(offsetof(struct bp_state, list) == 0x40 && sizeof(struct bp_state) == 0x98, "bagpic.c struct state");
struct bp_item { uint32_t item, a; uint64_t b[3], list; uint16_t n, c[3]; };   /* the game's; sorted by item */
struct bp_pic { uint64_t key, a; uint32_t b, size; };
_Static_assert(sizeof(struct bp_item) == 0x30 && sizeof(struct bp_pic) == 0x18, "the game's item database");
static struct {                                    /* the game this belongs to */
    pid_t pid; int in, step;                       /* in: 1 = its code is in, -1 = not possible (told); step 3 = our texture is ready */
    uint64_t items; uint16_t n;                    /* the database as last walked through, and in it: */
    uint64_t bag_at, cigs_at, list;
    const char *said;
} g_bp;

static const char BP_SHARED[] = "another item has the same pictures, so they stay";
static int bp_rd(uint64_t a, void *v, size_t n) { return phys_rw(a, v, n, 0); }
static int bp_put(size_t off, const void *v, size_t n) { return phys_rw(g_base + BP_S + off, (void *)(uintptr_t)v, n, 1); }
#define BP_PUT(field, v) bp_put(offsetof(struct bp_state, field), &(v), sizeof(v))
static void bp_say(const char *why) {              /* why the tile is as it is; each once in a row */
    if (g_bp.said != why) lg("Coke Baggie picture: %s", why);
    g_bp.said = why;
}
static void bp_not(const char *why) {
    g_bp.in = -1;
    bp_say(why);
    check_value("Coke Baggie picture", CHECK_WRONG, "none: %s", why);
}
/* image, its pixels, its texture, one more owner for that so that the game never frees it: each step once its answer is there */
static int bp_step(struct bp_state *s) {
    static const uint32_t make = 1, texture = 3;
    uint16_t owners;
    switch (g_bp.step) {
    case 0:
        if (!(s->manager = ic_tm())) return 0;     /* the game's UI is not up yet */
        if (BP_PUT(manager, s->manager) || BP_PUT(req, make)) return -1;
        return 1;
    case 1:
        if (!s->done) return 0;
        return s->done == 1 && !ic_fill_with("Coke Baggie picture", s->image, BAGPIC_RGBA) && !BP_PUT(req, texture) ? 1 : -1;
    case 2:
        if (s->done != 3) return 0;
        if (!(s->texture = ic_check_tex_of("Coke Baggie picture", s->image, s->ui)) || rc_rd(s->texture + 0x46, &owners, 2)) return -1;
        owners++;
        return rc_wr(s->texture + 0x46, &owners, 2) || BP_PUT(texture, s->texture) ? -1 : 1;
    }
    return 0;
}
/* The real key of the file that the game finds for a key, 0 = not in this copy (or not to be read just now). */
static uint64_t bp_file(uint64_t key) {
    static uint64_t part[4096];
    uint32_t i = key & 0xFFF; uint16_t n; uint8_t fast; uint64_t at, pack, keys, real;
    if (bp_rd(g_base + BP_FILES_FAST, &fast, 1) || !fast || bp_rd(g_base + BP_FILES_N + 2 * i, &n, 2) || !n || n > 4096 ||
        bp_rd(g_base + BP_FILES + 8 * i, &at, 8) || !at || bp_rd(at, part, 8u * n)) return 0;
    for (int k = 0; k < n; k++)
        if ((part[k] & 0x1FFFFFFFFFFull) == key >> 23)
            return bp_rd(g_base + BP_PACKS + 8 * (part[k] >> 41 & 0xFF), &pack, 8) || !pack || bp_rd(pack + 0x10, &keys, 8) || !keys ||
                   bp_rd(keys + 8 * (part[k] >> 49), &real, 8) || (real ^ key) & ~0x7FF000ull ? 0 : real;
    return 0;
}
/* The database, walked through whenever it is not the one of the last look: both items there, all sorted, the baggie's pictures no other item's. */
static const char *bp_walk(uint64_t items, uint16_t n, struct bp_item *bag) {
    static struct bp_item part[256];
    uint64_t bag_at = 0, cigs_at = 0; uint32_t last = 0;
    g_bp.items = 0;
    for (int again = 0; again < 2; again++) {
        for (uint32_t i = 0; i < n; i++) {
            const struct bp_item *t = &part[i % 256];
            if (i % 256 == 0 && (proc_cr3(g_pid) != g_cr3 || bp_rd(items + i * sizeof *t, part, (n - i < 256 ? n - i : 256u) * sizeof *t))) return "the game's items could not be read";
            if (!again && i && t->item <= last) return "the game's items are not in the order we know";
            last = t->item;
            if (t->item == BP_CIGS) cigs_at = items + i * sizeof *t;
            if (t->item == BP_BAG) { bag_at = items + i * sizeof *t; *bag = *t; }
            else if (again && t->n && t->list < bag->list + bag->n * sizeof(struct bp_pic) && bag->list < t->list + t->n * sizeof(struct bp_pic)) {
                if (g_bp.said != BP_SHARED) lg("Coke Baggie picture: item %08x has the same pictures", t->item);
                return BP_SHARED;
            }
        }
        if (!bag_at || !cigs_at) return !bag_at ? "the game's items have no record of the baggie" : "the game's items have no record of the cigarettes";
        if (!bag->n || !bag->list) return "the baggie's record has no pictures";
        if (bag->n > BP_PICS || bag->list & 7) return "the baggie's record is not as we know it";
    }
    g_bp.items = items; g_bp.n = n; g_bp.bag_at = bag_at; g_bp.cigs_at = cigs_at; g_bp.list = bag->list;
    return NULL;
}
static int bp_pics(const struct bp_item *t, struct bp_pic *p) { return !t->list || t->list & 7 || !t->n || t->n > BP_PICS || bp_rd(t->list, p, t->n * sizeof *p); }
/* the picture the wheel takes of these: the first of the two sizes whose file is there, 0 = none */
static uint64_t bp_wheel(const struct bp_pic *p, int n) {
    static const uint32_t sizes[2] = { 0xAB4B056Du, 0x3008C430u };   /* the wheel's own, "inventory" */
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < n; i++) if (p[i].size == sizes[s]) { if (bp_file(p[i].key)) return p[i].key; break; }
    return 0;
}
#ifdef BAGPIC_DEV
static void bp_list(const char *who, const struct bp_pic *p, int n) {
    for (int i = 0; i < n; i++) lg("Coke Baggie picture: %s, picture %d of %d: key %016llx size %08x, %s", who, i + 1, n, (unsigned long long)p[i].key, p[i].size,
                                   bp_file(p[i].key) ? "file there" : "FILE NOT IN THIS COPY");
}
/* /data/leonida-ee/bagpic.txt with a key in hex: the tile shows that picture of the game instead of ours, to see how far the way works */
static uint64_t bp_other(void) {
    FILE *f = fopen("/data/leonida-ee/bagpic.txt", "r");
    unsigned long long k = 0;
    if (f) { if (fscanf(f, "%llx", &k) != 1) k = 0; fclose(f); }
    return k ? bp_file(k) : 0;                     /* its real key: any other must never get into the game */
}
#endif
/* The baggie's record in the game's item database: our key over its pictures (on), or the game's own keys back. NULL = as wanted */
static const char *bp_record(struct bp_state *s, int on) {
    uint64_t db, items, want = 0, now[BP_PICS]; uint16_t n; struct bp_item bag, cigs; struct bp_pic p[BP_PICS], c[BP_PICS]; int change = 0;
    if (bp_rd(g_base + BP_ITEMS, &db, 8) || !db || bp_rd(db + 0x110, &items, 8) || bp_rd(db + 0x118, &n, 2) || !items || !n) return "the game's items are not loaded";
    int known = g_bp.items == items && g_bp.n == n && !bp_rd(g_bp.bag_at, &bag, sizeof bag) && bag.item == BP_BAG && bag.list == g_bp.list && bag.n && bag.n <= BP_PICS;
    if (!known) { const char *why = bp_walk(items, n, &bag); if (why) return why; }
    if (bp_pics(&bag, p)) return "the baggie's pictures could not be read";
    for (int i = 0; i < bag.n; i++) {              /* now = as it stands there, p = the game's own */
        now[i] = p[i].key;
        if (s->list == bag.list && s->n == bag.n && (now[i] == s->ours || now[i] == s->marked)) p[i].key = s->game[i];
    }
    if (on) {
        if (bp_rd(g_bp.cigs_at, &cigs, sizeof cigs) || cigs.item != BP_CIGS || bp_pics(&cigs, c)) return "the cigarettes' pictures could not be read";
#ifdef BAGPIC_DEV
        if (!known) { bp_list("cigarettes", c, cigs.n); bp_list("baggie", p, bag.n); }
#endif
        if (bp_wheel(p, bag.n)) return "this copy has the baggie's own picture";
        uint64_t real = bp_wheel(c, cigs.n);
        if (!real) return "the cigarettes have no picture in this copy";
        if (!s->marked) { s->marked = real ^ BP_MARK; if (BP_PUT(marked, s->marked)) return "our key could not be written"; }
        if (s->marked != (real ^ BP_MARK)) return "the cigarettes have another picture than before";   /* the first marked key stays: the UI may hold it */
        want = s->marked;
#ifdef BAGPIC_DEV
        uint64_t other = bp_other();
        if (other) want = other;
#endif
    }
    for (int i = 0; i < bag.n; i++) change += now[i] != (on ? want : p[i].key);
    if (!change) return NULL;
    if (on) {                                      /* first the notes: the next Leonida in this game has to know the game's own keys */
        s->list = bag.list; s->n = bag.n; s->ours = want;
        for (int i = 0; i < bag.n; i++) s->game[i] = p[i].key;
        if (bp_put(offsetof(struct bp_state, list), &s->list, sizeof *s - offsetof(struct bp_state, list))) return "our notes could not be written";
    }
    for (int i = 0; i < bag.n; i++) {              /* a key each, never a whole picture: the game may read it now */
        uint64_t key = on ? want : p[i].key;
        if (now[i] != key && phys_rw(bag.list + i * sizeof *p, &key, 8, 1)) return "the baggie's record could not be written";
    }
    lg("Coke Baggie picture: %d keys changed in its record at %llx, %016llx now%s", change, (unsigned long long)g_bp.bag_at, (unsigned long long)(on ? want : p[0].key), on ? "" : ", the game's own");
    return NULL;
}
static void bagpic_tick(void) {
    static struct bp_state s;
    int on = uc_wanted() && g_cfg[cfg_index("Uncensored")];   /* g_cfg: switched off while the game runs */
    if (g_bp.pid != g_pid) { memset(&g_bp, 0, sizeof g_bp); g_bp.pid = g_pid; }
    if (g_bp.in < 0 || !g_own) return;             /* no memory block: baggie.h tells */
    if (!g_bp.in) {
        if (!on) return;
        int was = live_state(gBP, N_LINES(gBP));
        if (!was) lg_step("Coke Baggie: writing its picture's code now");
        if (was < 0 || (!was && live_write(gBP, N_LINES(gBP), 1))) { bp_not(was < 0 ? "other code is in its place, another mod's or another Leonida build's" : "its code could not be written"); return; }
        g_bp.in = 1;
        lg_step(was ? "Coke Baggie: its picture's code is still in" : "Coke Baggie: its picture's code is in");
    }
    if (bp_rd(g_base + BP_S, &s, sizeof s)) return;
    if (g_bp.step < 3) {                           /* a Leonida before this one may have done some of it */
        if (!g_bp.step && s.texture) g_bp.step = 3;
        else if (!g_bp.step && s.req) g_bp.step = s.req >= 3 ? 2 : 1;
        int r = bp_step(&s);
        if (r < 0) { bp_not("the game made no texture for it"); return; }
        g_bp.step += r;
    }
    const char *why = g_bp.step < 3 ? "our picture is not made yet" : bp_record(&s, on && !s.refused);
    if (!why) why = !on ? "Uncensored is off" : s.refused ? "OUR TEXTURE IS GONE" : s.ours != s.marked ? "the picture of bagpic.txt" : !s.asked ? "ready, the game has not asked for it yet" : !s.handed ? "asked for, not drawn yet" : "drawn";
    bp_say(why);
    check_ran("Coke Baggie picture", s.runs);
    check_value("Coke Baggie picture", s.refused ? CHECK_WRONG : s.handed ? CHECK_OK : CHECK_WAITS, "%s; step %d, asked for %u times, handed over %u times, refused %u times", why, g_bp.step, s.asked, s.handed, s.refused);
}
#endif
