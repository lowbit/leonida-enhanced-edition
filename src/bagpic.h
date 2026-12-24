/* Uncensored, the pictures of the Coke Baggie and the two Manifesticks: the payload's side of bagpic/bagpic.c, and a thing for the hand when a Manifestick's
   own is not in this copy. uncensored.h calls bagpic_tick once a second while the game shows the items (region word without its two bits); that call is
   all the option knows of it. Included by vipatch.c, after the radio's own picture, whose functions it uses for its textures. */
#ifndef LEONIDA_BAGPIC_H
#define LEONIDA_BAGPIC_H
#include "data_bagpic.h"

#define BP_MARK(i) (0x1000ull << (i))              /* bagpic/stub.asm MARKS: the game's list of files does not look at these bits of a key */
#define BP_S    0xE81A000u
#define BP_CIGS 0x3C9C3511u
#define BP_VAPE 0xDBECA8C0u
#define BP_PICS 8                                  /* an item with more pictures is not what we know */
static const struct { uint32_t item; const char *name; const unsigned char *rgba; int thing; } BP_OURS[] = {   /* thing: he holds one, bp_thing */
    { 0x86C4F67D, "Coke Baggie picture", BAGPIC_BAGGIE, 0 },
    { 0x06210773, "Vitality Manifestick picture", BAGPIC_VITALITY, 1 },
    { 0x38586BE1, "Pure Manifestick picture", BAGPIC_PURE, 1 },
};
enum { BP_N = sizeof BP_OURS / sizeof BP_OURS[0] };
static const uint32_t BP_SIZES[2] = { 0xAB4B056Du, 0x3008C430u };   /* the wheel's own, "inventory": the sizes it takes, in this order. A third, for an item
                                                                       that cannot be used just now, it asks for first and goes on when the file is missing, as here */
struct bp_shown {                                  /* bagpic/bagpic.c struct shown */
    uint64_t image, ui, texture;
    uint32_t asked, handed, refused, name;         /* from here only the payload's: the game's own name and key of the thing in his hand, and */
    uint64_t game[2], model;                       /* its keys of the item's pictures, by BP_SIZES */
};
struct bp_state {                                  /* bagpic/bagpic.c struct state */
    uint32_t req, done;
    uint64_t real, manager;
    uint32_t runs, which;
    uint64_t free[4];
    struct bp_shown item[BP_N];
};
_Static_assert(offsetof(struct bp_state, item) == 0x40 && sizeof(struct bp_shown) == 0x40 && sizeof(struct bp_state) == 0x100, "bagpic.c struct state");
struct bp_item { uint32_t item, a; uint64_t b[3], list; uint16_t n, c[3]; };   /* the game's; sorted by item */
struct bp_pic { uint64_t key, a; uint32_t b, size; };
struct bp_main { uint32_t item, a[9]; uint64_t model; uint32_t name, b[13]; };   /* the game's other record of an item, sorted too */
_Static_assert(sizeof(struct bp_item) == 0x30 && sizeof(struct bp_pic) == 0x18 && sizeof(struct bp_main) == 0x68 && offsetof(struct bp_main, model) == 0x28, "the game's item database");
static struct {                                    /* the game this belongs to */
    pid_t pid; int in, which, step, failed;        /* in: 1 = its code is in, -1 = not possible (told). which: whose picture is made now, those before it are ready */
    uint64_t items; uint16_t n;                    /* the database as last walked through, and in it: */
    uint64_t cigs_at;
    struct { uint64_t at, list; const char *not, *said; int hand, seen; } of[BP_N];   /* not: why this record cannot be used. hand: BP_HAND as told, seen: at the last look */
    int no_file;                                   /* BP_NO_FILE at the last look */
} g_bp;

static const char BP_SHARED[] = "another item has the same pictures, so they stay", BP_NO_FILE[] = "the cigarettes have no picture in this copy";
static int bp_rd(uint64_t a, void *v, size_t n) { return phys_rw(a, v, n, 0); }
static int bp_put(size_t off, const void *v, size_t n) { return phys_rw(g_base + BP_S + off, (void *)(uintptr_t)v, n, 1); }
#define BP_PUT(field, v) bp_put(offsetof(struct bp_state, field), &(v), sizeof(v))
#define BP_PUT_OF(i, field, v) bp_put(offsetof(struct bp_state, item) + (i) * sizeof(struct bp_shown) + offsetof(struct bp_shown, field), &(v), sizeof(v))
static void bp_say(int i, const char *why) {       /* why the tile is as it is; each once in a row */
    if (g_bp.of[i].said != why) lg("%s: %s", BP_OURS[i].name, why);
    g_bp.of[i].said = why;
}
static void bp_not(const char *why) {
    if (own_gone(g_pid)) return;                   /* no fault: the game closed */
    g_bp.in = -1;
    for (int i = 0; i < BP_N; i++) {
        bp_say(i, why);
        check_value(BP_OURS[i].name, CHECK_WRONG, "none: %s", why);
    }
}
/* image, its pixels, its texture, one more owner for that so that the game never frees it: each step once its answer is there */
static int bp_step(const struct bp_state *s, int i) {
    static const uint32_t none = 0, make = 1, texture = 3;
    const struct bp_shown *t = &s->item[i];
    uint32_t which = (uint32_t)i; uint16_t owners; uint64_t manager, tex;
    switch (g_bp.step) {
    case 0:
        if (!(manager = ic_tm())) return 0;        /* the game's UI is not up yet */
        if (BP_PUT(manager, manager) || BP_PUT(which, which) || BP_PUT(done, none) || BP_PUT(req, make)) return -1;
        return 1;
    case 1:
        if (!s->done) return 0;
        return s->done == 1 && !ic_fill_with(BP_OURS[i].name, t->image, BP_OURS[i].rgba) && !BP_PUT(req, texture) ? 1 : -1;
    case 2:
        if (s->done != 3) return 0;
        if (!(tex = ic_check_tex_of(BP_OURS[i].name, t->image, t->ui)) || rc_rd(tex + 0x46, &owners, 2)) return -1;
        owners++;
        return rc_wr(tex + 0x46, &owners, 2) || BP_PUT_OF(i, texture, tex) ? -1 : 1;
    }
    return 0;
}
static void bp_make(struct bp_state *s) {          /* the next step of the next picture. A Leonida before this one may have done some of it */
    if (g_bp.failed) return;
    while (!g_bp.step && g_bp.which < BP_N && s->item[g_bp.which].texture) g_bp.which++;
    if (g_bp.which >= BP_N) return;
    if (!g_bp.step && s->req && s->which == (uint32_t)g_bp.which) g_bp.step = s->req >= 3 ? 2 : 1;
    int r = bp_step(s, g_bp.which);
    if (r < 0) { g_bp.failed = !own_gone(g_pid); return; }
    if ((g_bp.step += r) < 3) return;
    g_bp.step = 0;
    g_bp.which++;
}
/* Is the file of a key in this copy? As the game finds it. 0 also when it is not to be read just now */
static int bp_file(uint64_t key) {
    static uint64_t part[4096];
    uint32_t i = key & 0xFFF; uint16_t n; uint8_t fast; uint64_t at, pack, keys, real;
    if (bp_rd(g_base + BP_FILES_FAST, &fast, 1) || !fast || bp_rd(g_base + BP_FILES_N + 2 * i, &n, 2) || !n || n > 4096 ||
        bp_rd(g_base + BP_FILES + 8 * i, &at, 8) || !at || bp_rd(at, part, 8u * n)) return 0;
    for (int k = 0; k < n; k++)
        if ((part[k] & 0x1FFFFFFFFFFull) == key >> 23)
            return bp_rd(g_base + BP_PACKS + 8 * (part[k] >> 41 & 0xFF), &pack, 8) || !pack || bp_rd(pack + 0x10, &keys, 8) || !keys ||
                   bp_rd(keys + 8 * (part[k] >> 49), &real, 8) || (real ^ key) & ~0x7FF000ull ? 0 : 1;
    return 0;
}
/* The database, walked through whenever it is not the one of the last look: all sorted, the cigarettes there, and for each of our items
   its record, with pictures that are no other item's. */
static const char *bp_walk(uint64_t items, uint16_t n) {
    static struct bp_item part[256];
    struct bp_item ours[BP_N] = {0}; uint64_t cigs_at = 0; uint32_t last = 0;
    g_bp.items = 0;
    for (int i = 0; i < BP_N; i++) g_bp.of[i].at = g_bp.of[i].list = 0, g_bp.of[i].not = "the game's items have no record of it";
    for (int again = 0; again < 2; again++)
        for (uint32_t k = 0; k < n; k++) {
            const struct bp_item *t = &part[k % 256];
            if (k % 256 == 0 && (proc_cr3(g_pid) != g_cr3 || bp_rd(items + k * sizeof *t, part, (n - k < 256 ? n - k : 256u) * sizeof *t))) return "the game's items could not be read";
            if (!again && k && t->item <= last) return "the game's items are not in the order we know";
            last = t->item;
            if (t->item == BP_CIGS) cigs_at = items + k * sizeof *t;
            for (int i = 0; i < BP_N; i++) {
                struct bp_item *o = &ours[i];
                if (!again && t->item == BP_OURS[i].item) {
                    *o = *t;
                    g_bp.of[i].at = items + k * sizeof *t; g_bp.of[i].list = t->list;
                    g_bp.of[i].not = !t->n || !t->list ? "its record has no pictures" : t->n > BP_PICS || t->list & 7 ? "its record is not as we know it" : NULL;
                } else if (again && t->item != BP_OURS[i].item && !g_bp.of[i].not && t->list < o->list + o->n * sizeof(struct bp_pic) && o->list < t->list + t->n * sizeof(struct bp_pic)) {
                    lg("%s: item %08x has the same pictures", BP_OURS[i].name, t->item);
                    g_bp.of[i].not = BP_SHARED;
                }
            }
        }
    if (!cigs_at) return "the game's items have no record of the cigarettes";
    g_bp.items = items; g_bp.n = n; g_bp.cigs_at = cigs_at;
    return NULL;
}
static int bp_pics(const struct bp_item *t, struct bp_pic *p) { return !t->list || t->list & 7 || !t->n || t->n > BP_PICS || bp_rd(t->list, p, t->n * sizeof *p); }
static int bp_size(const struct bp_pic *p, int n, int s) { for (int k = 0; k < n; k++) if (p[k].size == BP_SIZES[s]) return k; return -1; }
/* the picture the wheel takes of these: the first of the sizes whose file is there, 0 = none */
static uint64_t bp_wheel(const struct bp_pic *p, int n) {
    for (int s = 0; s < 2; s++) { int k = bp_size(p, n, s); if (k >= 0 && bp_file(p[k].key)) return p[k].key; }
    return 0;
}
/* Is everything there that all items need? db, items: as just read, for a second look before a write. NULL = yes */
static const char *bp_ready(uint64_t *db, uint64_t *items) {
    uint16_t n; struct bp_item t;
    if (bp_rd(g_base + BP_ITEMS, db, 8) || !*db || bp_rd(*db + 0x110, items, 8) || bp_rd(*db + 0x118, &n, 2) || !*items || !n) return "the game's items are not loaded";
    int known = g_bp.items == *items && g_bp.n == n;
    for (int i = 0; known && i < BP_N; i++)
        if (g_bp.of[i].at) known = !bp_rd(g_bp.of[i].at, &t, sizeof t) && t.item == BP_OURS[i].item && t.list == g_bp.of[i].list;
    return known ? NULL : bp_walk(*items, n);
}
/* An item's record in the game's database: our key over its pictures (on), or the game's own keys back. Only the sizes the wheel takes. NULL = as wanted */
static const char *bp_record(struct bp_state *s, int i, int on, uint64_t db, uint64_t items) {
    struct bp_shown *t = &s->item[i]; struct bp_item rec, rec_now, cigs; struct bp_pic p[BP_PICS], c[BP_PICS]; uint64_t db_now, items_now, now[2] = {0}, want; int at[2], change = 0;
    if (g_bp.of[i].not) return g_bp.of[i].not;
    if (bp_rd(g_bp.of[i].at, &rec, sizeof rec) || bp_pics(&rec, p)) return "its pictures could not be read";
    for (int k = 0; k < 2; k++) {                  /* now = as it stands there, p = the game's own */
        if ((at[k] = bp_size(p, rec.n, k)) < 0) continue;
        now[k] = p[at[k]].key;
        if (s->real && now[k] == (s->real ^ BP_MARK(i))) p[at[k]].key = t->game[k];
    }
    if (at[0] < 0 && at[1] < 0) return "its record has no picture of a size the wheel takes";
    if (on) {
        if (bp_rd(g_bp.cigs_at, &cigs, sizeof cigs) || cigs.item != BP_CIGS || bp_pics(&cigs, c)) return "the cigarettes' pictures could not be read";
        if (bp_wheel(p, rec.n)) return "this copy has its own picture";
        uint64_t real = bp_wheel(c, cigs.n);
        if (!real) return BP_NO_FILE;
        if (!s->real) { s->real = real; if (BP_PUT(real, s->real)) { s->real = 0; return "our key could not be written"; } }
        if (s->real != real) return "the cigarettes have another picture than before";   /* the first one stays: the UI may hold a key made of it */
    }
    want = s->real ^ BP_MARK(i);
    for (int k = 0; k < 2; k++) change += at[k] >= 0 && now[k] != (on ? want : p[at[k]].key);
    if (!change) return NULL;
    /* The game runs on. These items are made while it starts and stayed where they were at every load of a save (measured), so what is left is a game that
       closes, and a new list in the milliseconds since the first read above: looked at again right before the write. A stop would add nothing to that. */
    if (own_gone(g_pid) || bp_rd(g_base + BP_ITEMS, &db_now, 8) || db_now != db || bp_rd(db + 0x110, &items_now, 8) || items_now != items || bp_rd(g_bp.of[i].at, &rec_now, sizeof rec_now) || memcmp(&rec_now, &rec, sizeof rec))
        return "the game's items changed just now";
    if (on) {                                      /* first the notes: the next Leonida in this game has to know the game's own keys */
        for (int k = 0; k < 2; k++) t->game[k] = at[k] < 0 ? 0 : p[at[k]].key;
        if (BP_PUT_OF(i, game, t->game)) return "our notes could not be written";
    }
    for (int k = 0; k < 2; k++) {                  /* a key each, never a whole picture: the game may read it now */
        if (at[k] < 0) continue;
        uint64_t key = on ? want : p[at[k]].key;
        if (now[k] != key && phys_rw(rec.list + at[k] * sizeof *p, &key, 8, 1)) return "its record could not be written";
    }
    lg("%s: %d keys changed in its record at %llx%s", BP_OURS[i].name, change, (unsigned long long)g_bp.of[i].at, on ? "" : ", the game's own now");
    return NULL;
}
/* The other record of an item, 0 = none */
static uint64_t bp_main_at(uint64_t list, uint16_t n, uint32_t item, struct bp_main *r) {
    for (uint32_t lo = 0, hi = n; lo < hi;) {
        uint32_t k = (lo + hi) / 2;
        if (bp_rd(list + k * sizeof *r, r, sizeof *r)) return 0;
        if (r->item == item) return list + k * sizeof *r;
        if (r->item < item) lo = k + 1; else hi = k;
    }
    return 0;
}
/* A Manifestick is smoked with the vape's action, which puts the item's own model into his hand. If the file of that is not in this copy and the vape's is,
   he gets the vape's (330 models of the game belong to more than one item): without its model the baggie's own action took it and did nothing.
   The game reads a record's model when it needs it and keeps a copy (as far as followed), and no save holds it. */
static const char *const BP_HAND[] = { "", "its own model", "the vape's model, its own is not in this copy", "no model in this copy, not the vape's either" };
enum { BP_OWN = 1, BP_VAPES, BP_NONE };
static void bp_thing(struct bp_state *s, int i, int on, uint64_t db) {
    struct bp_shown *t = &s->item[i]; struct bp_main r, vape = {0}; uint64_t list, at, db_now; uint16_t n;
    if (bp_rd(db + 0x58, &list, 8) || bp_rd(db + 0x60, &n, 2) || !list || !n || !(at = bp_main_at(list, n, BP_OURS[i].item, &r)) || !r.model) return;
    int given = t->model && r.model != t->model;   /* he has the vape's from us, or from a Leonida before this one */
    if (!on && !given) { g_bp.of[i].hand = 0; return; }
    int to = !on || bp_file(given ? t->model : r.model) ? BP_OWN : given || (bp_main_at(list, n, BP_VAPE, &vape) && vape.model && bp_file(vape.model)) ? BP_VAPES : BP_NONE;
    int again = to == g_bp.of[i].seen; g_bp.of[i].seen = to;
    if (on && !again) return;                      /* at a load the game changes its list of files: true at two looks in a row */
    if ((to == BP_VAPES) != given) {
        uint64_t model = given ? t->model : vape.model; uint32_t name = given ? t->name : vape.name;
        if (!given && t->model != r.model && (BP_PUT_OF(i, name, r.name) || BP_PUT_OF(i, model, r.model))) return;   /* noted already: a write below failed, and the name there may be the vape's */
        if (own_gone(g_pid) || bp_rd(g_base + BP_ITEMS, &db_now, 8) || db_now != db) return;
        if (phys_rw(at + offsetof(struct bp_main, name), &name, 4, 1) || phys_rw(at + offsetof(struct bp_main, model), &model, 8, 1)) return;
    }
    if (to != g_bp.of[i].hand) lg("%.*s, in his hand: %s", (int)(strlen(BP_OURS[i].name) - strlen(" picture")), BP_OURS[i].name, BP_HAND[to]);
    g_bp.of[i].hand = on ? to : 0;
}
static void bagpic_tick(void) {
    static struct bp_state s;
    int on = uc_wanted() && g_cfg[cfg_index("Uncensored")], no_file = 0;   /* g_cfg: switched off while the game runs */
    uint64_t db = 0, items = 0;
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
    bp_make(&s);
    const char *all = g_bp.which ? bp_ready(&db, &items) : NULL;
    for (int i = 0; i < BP_N && !own_gone(g_pid); i++) {
        const struct bp_shown *t = &s.item[i];
        const char *why = i < g_bp.which ? all ? all : bp_record(&s, i, on && !t->refused, db, items) : g_bp.failed ? "the game made no texture for it" : "our picture is not made yet";
        if (!all && db && BP_OURS[i].thing) bp_thing(&s, i, on, db);
        if (own_gone(g_pid)) return;
        no_file |= why == BP_NO_FILE;
        if (why == BP_NO_FILE && !g_bp.no_file) continue;   /* at a load the game changes its list of files: true only when it stays */
        if (!why) why = !on ? "Uncensored is off" : t->refused ? "OUR TEXTURE IS GONE" : !t->asked ? "ready, the game has not asked for it yet" : !t->handed ? "asked for, not drawn yet" : "drawn";
        bp_say(i, why);
        check_value(BP_OURS[i].name, t->refused || (g_bp.failed && i >= g_bp.which) ? CHECK_WRONG : t->handed ? CHECK_OK : CHECK_WAITS, "%s; asked for %u times, handed over %u times, refused %u times%s%s", why, t->asked, t->handed, t->refused,
                    g_bp.of[i].hand ? "; in his hand: " : "", BP_HAND[g_bp.of[i].hand]);
    }
    g_bp.no_file = no_file;
    check_ran(BP_OURS[0].name, s.runs);
}
#endif
