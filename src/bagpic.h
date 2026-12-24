/* Uncensored, the pictures of the Coke Baggie and the two Manifesticks: which keys the game's items get, own_pic.h makes and shows them.
   uncensored.h calls bagpic_tick once a second while the game shows the items (region word without its two bits); that call is
   all the option knows of it. Included by vipatch.c, after the radio, which has own_pic.h. */
#ifndef LEONIDA_BAGPIC_H
#define LEONIDA_BAGPIC_H
#define BP_CIGS 0x3C9C3511u
#define BP_PICS 8                                  /* an item with more pictures is not what we know */
static const struct { uint32_t item; const char *name; const unsigned char *rgba; int held; } BP_OURS[] = {   /* held: bp_hand */
    { 0x86C4F67D, "Coke Baggie picture", BAGPIC_BAGGIE, 0 },
    { 0x06210773, "Vitality Manifestick picture", BAGPIC_VITALITY, 1 },
    { 0x38586BE1, "Pure Manifestick picture", BAGPIC_PURE, 1 },
};
_Static_assert(sizeof BP_OURS / sizeof BP_OURS[0] == BP_N, "own_pic.h BP_N");
static const uint32_t BP_SIZES[2] = { 0xAB4B056Du, 0x3008C430u };   /* the wheel's own, "inventory": the sizes it takes, in this order. A third, for an item
                                                                       that cannot be used just now, it asks for first and goes on when the file is missing, as here */
struct bp_item { uint32_t item, a; uint64_t b[3], list; uint16_t n, c[3]; };   /* the game's; sorted by item */
struct bp_pic { uint64_t key, a; uint32_t b, size; };
struct bp_main { uint32_t item, a[9]; uint64_t model, b[7]; };   /* the game's other record of an item, sorted too */
_Static_assert(sizeof(struct bp_item) == 0x30 && sizeof(struct bp_pic) == 0x18 && sizeof(struct bp_main) == 0x68 && offsetof(struct bp_main, model) == 0x28, "the game's item database");
static struct {                                    /* the game this belongs to */
    pid_t pid; int in, which, failed;              /* in: 1 = its code is in, -1 = not possible (told). which: whose picture is made now, those before it are ready */
    uint64_t items; uint16_t n;                    /* the database as last walked through, and in it: */
    uint64_t cigs_at;
    struct { uint64_t at, list; const char *not, *said; int hand, seen; } of[BP_N];   /* not: why this record cannot be used. hand: BP_HAND as told, seen: as at the last look */
    int no_file;                                   /* BP_NO_FILE at the last look */
} g_bp;

static const char BP_SHARED[] = "another item has the same pictures, so they stay", BP_NO_FILE[] = "the cigarettes have no picture in this copy";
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
/* Only for the log: a Manifestick is smoked with the vape's action, which puts the item's own model into his hand. Is a file of its key in this copy?
   If a stick does nothing, that is the first thing to know. Another item's model in its record is no way out: the game knows a used item by its model, too,
   in a list that goes into the saves. */
static const char *const BP_HAND[] = { "", "in the game's list of files", "NOT in the game's list of files" };
static void bp_hand(int i, uint64_t db) {
    struct bp_main r = {0}; uint64_t list; uint16_t n;
    if (bp_rd(db + 0x58, &list, 8) || bp_rd(db + 0x60, &n, 2) || !list) return;
    for (uint32_t lo = 0, hi = n; lo < hi && r.item != BP_OURS[i].item;) {
        uint32_t k = (lo + hi) / 2;
        if (bp_rd(list + k * sizeof r, &r, sizeof r)) return;
        if (r.item < BP_OURS[i].item) lo = k + 1; else hi = k;
    }
    if (r.item != BP_OURS[i].item) return;
    int is = r.model && bp_file(r.model) ? 1 : 2, again = is == g_bp.of[i].seen;
    g_bp.of[i].seen = is;
    if (!again || is == g_bp.of[i].hand) return;   /* at a load the game changes its list of files: true at two looks in a row */
    g_bp.of[i].hand = is;
    lg("%.*s: the model for his hand is %s", (int)(strlen(BP_OURS[i].name) - strlen(" picture")), BP_OURS[i].name, BP_HAND[is]);
}
static void bagpic_tick(void) {
    static struct bp_state s;
    int on = uc_wanted() && g_cfg[cfg_index("Uncensored")], no_file = 0;   /* g_cfg: switched off while the game runs */
    uint64_t db = 0, items = 0;
    if (g_bp.pid != g_pid) { memset(&g_bp, 0, sizeof g_bp); g_bp.pid = g_pid; }
    if (g_bp.in < 0 || !g_own) return;             /* no memory block: baggie.h tells */
    if (!g_bp.in) {
        if (!on) return;
        const char *not = pic_code();
        if (not) { bp_not(not); return; }
        g_bp.in = 1;
    }
    if (bp_rd(g_base + BP_S, &s, sizeof s)) return;
    while (!g_bp.failed && g_bp.which < BP_N) {    /* the next step of the next picture */
        int i = g_bp.which, had = s.item[i].texture != 0, r = pic_make(&s, i, BP_OURS[i].name, BP_OURS[i].rgba);
        if (r > 0) g_bp.which++;
        g_bp.failed = r < 0;
        if (!had) break;
    }
    const char *all = g_bp.which ? bp_ready(&db, &items) : NULL;
    for (int i = 0; i < BP_N && !own_gone(g_pid); i++) {
        const struct bp_shown *t = &s.item[i];
        const char *why = i < g_bp.which ? all ? all : bp_record(&s, i, on && !t->refused, db, items) : g_bp.failed ? "the game made no texture for it" : "our picture is not made yet";
        if (!all && db && BP_OURS[i].held) bp_hand(i, db);
        if (own_gone(g_pid)) return;
        no_file |= why == BP_NO_FILE;
        if (why == BP_NO_FILE && !g_bp.no_file) continue;   /* at a load the game changes its list of files: true only when it stays */
        if (!why) why = !on ? "Uncensored is off" : t->refused ? "OUR TEXTURE IS GONE" : !t->asked ? "ready, the game has not asked for it yet" : !t->handed ? "asked for, not drawn yet" : "drawn";
        bp_say(i, why);
        check_value(BP_OURS[i].name, t->refused || (g_bp.failed && i >= g_bp.which) ? CHECK_WRONG : t->handed ? CHECK_OK : CHECK_WAITS, "%s; asked for %u times, handed over %u times, refused %u times%s%s", why, t->asked, t->handed, t->refused,
                    g_bp.of[i].hand ? "; the model for his hand is " : "", BP_HAND[g_bp.of[i].hand]);
    }
    g_bp.no_file = no_file;
    check_ran(BP_OURS[0].name, s.runs);
}
#endif
