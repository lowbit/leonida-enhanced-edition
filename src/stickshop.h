/* Uncensored, the two Manifesticks in the game's shops. No shop has them; the shops that sell the Driip Vape sell them too while the
   option is on. No code of the game is changed and nothing of its data is written over: a list gets a longer copy in memory of ours,
   and the list's {pointer, how many} is pointed there. Off: the game's own pointer is put back.
     menu places   the shop types' menus: a node's items, 0x18 each. The new entries are the vape's with another item number
     stock lists   what one shop has: {item, kind}, 8 each
     prices        every price of the game, sorted by item, 0x28 each. Vitality is in it ($5), Pure is not and gets Vitality's
   The game reads these tables again at each question, pointer first, then the count; so ours has the game's own entries first (lists), the
   pointer goes in before the longer count, and out after it. The prices are 1 MB: sp_memory asks the game's own mmap for that,
   on the pad thread, right after our block is made. Included by vipatch.c after uncensored.h, which calls sp_tick once a second. */
#ifndef LEONIDA_STICKSHOP_H
#define LEONIDA_STICKSHOP_H
#include "data_shops.h"

#define SP_S      0xE82C000u                       /* struct sp_state */
#define SP_STUB   0xE82C300u                       /* the call of mmap, 64 B */
#define SP_LISTS  0xE82C400u                       /* our longer lists */
#define SP_END    0xE82E000u                       /* caves:ignore: exclusive upper bound */
#define SP_MAGIC  0x504f48534b495453ull            /* "STIKSHOP" */
#define SP_MEM    (1088u << 10)                   /* room for 27852 prices */
#define SP_PRICE_LIST 0x30                         /* in the price data */
#define SP_VAPE   0xDBECA8C0u
#define SP_VIT    0x06210773u
#define SP_PURE   0x38586BE1u
#define SP_CASH   0x7C407083u
#define SP_BUY    0xC96FEC6Bu                      /* cost_shop_default */
#define SP_SLOTS  12
#define SP_MOST   64                               /* a longer list is not one we know */
#define SP_TRIES  5
#define SP_SETTLE 20000                            /* us between pointer and count: whoever read the one has read the other by then */
struct sp_list { uint64_t at; uint16_t n, room; uint32_t pad; };   /* the game's {pointer, how many, room} */
struct sp_slot { uint64_t at; struct sp_list game, ours; };        /* where it stands, what stood there, what we put */
struct sp_state { uint64_t magic, mem, shops, prices; uint32_t n, used; struct sp_slot slot[SP_SLOTS]; };
struct sp_node { uint32_t key, w[5]; struct sp_list kids, items; };
struct sp_item { uint32_t item, w[5]; };
struct sp_type { uint32_t type, pad; struct sp_list nodes, items; };
struct sp_stock { uint32_t list, pad; struct sp_list items; };
struct sp_price { uint32_t item, pad; uint64_t a; uint32_t item2, pad2; struct sp_list actions; };
struct sp_action { uint32_t action, many; uint64_t a; struct sp_list costs; uint64_t b[2]; };
_Static_assert(sizeof(struct sp_state) <= SP_STUB - SP_S && sizeof(struct sp_node) == 0x38 && sizeof(struct sp_item) == 0x18 && sizeof(struct sp_type) == 0x28 &&
               sizeof(struct sp_stock) == 0x18 && sizeof(struct sp_price) == 0x28 && sizeof(struct sp_action) == 0x30, "the game's shop data");
static struct { pid_t pid; const char *said; int tries, vit, pure; } g_sp;   /* tries: that failed in this game; vit, pure: what they cost, 0 = not sold */
static struct sp_state g_sps;

static int sp_rd(uint64_t a, void *v, size_t n) { static unsigned k; return (!(++k & 15) && own_gone(g_pid)) || phys_rw(a, v, n, 0); }   /* a closed game is seen soon, and before every write */
static int sp_wr(uint64_t a, const void *v, size_t n) { return own_gone(g_pid) || phys_rw(a, (void *)(uintptr_t)v, n, 1); }
static int sp_keep(void) { return sp_wr(g_base + SP_S, &g_sps, sizeof g_sps); }
/* a list as the game's own reader takes it, all of it */
static int sp_all(const struct sp_list *l, void *v, size_t size, int most) {
    return l->n && (!l->at || l->at & 3 || l->n > most || sp_rd(l->at, v, l->n * size)) ? -1 : l->n;
}
static void sp_say(const char *why) {
    if (g_sp.said != why) lg("Manifesticks in the shops: %s", why);
    g_sp.said = why;
}
/* our list over the game's, or the game's back: never a count that is longer than what the pointer beside it has */
static int sp_swap(uint64_t at, const struct sp_list *l, int longer) {
    if (longer) return sp_wr(at, &l->at, 8) || (usleep(SP_SETTLE), sp_wr(at + 8, &l->n, 4)) ? -1 : 0;
    return sp_wr(at + 8, &l->n, 4) || (usleep(SP_SETTLE), sp_wr(at, &l->at, 8)) ? -1 : 0;
}
static int sp_stands(const struct sp_slot *t, const struct sp_list *l) { struct sp_list now; return !sp_rd(t->at, &now, 12) && now.at == l->at && now.n == l->n; }
/* data = ours, already written at to and read back; the note first, so that a Leonida after this one can put the game's back */
static int sp_put(uint64_t at, const struct sp_list *game, uint64_t to, int n) {
    if (g_sps.n >= SP_SLOTS) return -1;
    struct sp_slot *t = &g_sps.slot[g_sps.n];
    t->at = at; t->game = *game; t->ours = (struct sp_list){ to, (uint16_t)n, (uint16_t)n, 0 };
    if (!sp_stands(t, game)) return -1;
    g_sps.n++;
    return sp_keep() || sp_swap(at, &t->ours, 1) ? -1 : 0;
}
/* a longer copy of a short list: the game's entries, then the vape's again for each stick that is not in it. 1 = put, 0 = not wanted, -1 = failed */
static int sp_longer(uint64_t at, const struct sp_list *l, size_t size, int pure) {
    static uint8_t v[(SP_MOST + 2) * sizeof(struct sp_item)], back[sizeof v];
    int n = sp_all(l, v, size, SP_MOST), vape = -1, vit = 0, own_pure = 0;
    if (n < 0) return -1;
    for (int i = 0; i < n; i++) {
        uint32_t item; memcpy(&item, v + i * size, 4);
        if (item == SP_VAPE) vape = i;
        vit |= item == SP_VIT; own_pure |= item == SP_PURE;
    }
    if (vape < 0) return 0;
    for (int k = 0; k < 2; k++) {
        const uint32_t item = k ? SP_PURE : SP_VIT;
        if (k ? own_pure || !pure : vit) continue;
        memcpy(v + n * size, v + vape * size, size); memcpy(v + n * size, &item, 4); n++;
    }
    if (n == l->n) return 0;
    uint64_t to = g_base + SP_LISTS + g_sps.used;
    if (to + n * size > g_base + SP_END || sp_wr(to, v, n * size) || sp_rd(to, back, n * size) || memcmp(v, back, n * size)) return -1;
    g_sps.used += (uint32_t)(n * size + 15) & ~15u;
    return sp_put(at, l, to, n) ? -1 : 1;
}
/* the menu places with the vape under a node; places < 0 = something in it is not as we know it */
static void sp_walk(uint64_t node, int depth, int pure, int *seen, int *places) {
    struct sp_node d; uint64_t kids[SP_MOST];
    if (*places < 0 || !node || node & 7 || depth > 8 || ++*seen > 2000 || sp_rd(node, &d, sizeof d)) { *places = -1; return; }
    if (d.items.n && d.items.n <= SP_MOST) {
        int r = sp_longer(node + offsetof(struct sp_node, items), &d.items, sizeof(struct sp_item), pure);
        if (r < 0) { *places = -1; return; }
        *places += r;
    }
    int n = sp_all(&d.kids, kids, 8, SP_MOST);
    if (n < 0) *places = -1;
    for (int i = 0; i < n && *places >= 0; i++) sp_walk(kids[i], depth + 1, pure, seen, places);
}
/* what the game takes for an item: the first price of its default action in cash; 0 = none */
static int sp_cost(const struct sp_price *p) {
    struct sp_action a[8]; uint32_t c[2];
    int n = sp_all(&p->actions, a, sizeof *a, 8);
    for (int i = 0; i < n; i++)
        if (a[i].action == SP_BUY && a[i].costs.n == 1 && !sp_rd(a[i].costs.at, c, 8) && c[0] == SP_CASH) return (int)c[1];
    return 0;
}
/* the prices: Vitality's must be there; Pure's is put in, in a copy of the whole table. NULL = both have one */
static const char *sp_prices(uint64_t db) {
    struct sp_list l; struct sp_price *p; const char *why = NULL; int vit = -1, pure = -1, at = 0;
    if (sp_rd(db + SP_PRICE_LIST, &l, sizeof l) || !l.at || l.at & 7 || l.n < 1000) return "the game's prices are not as we know them";
    size_t n = l.n, size = (n + 1) * sizeof *p;
    if (!(p = malloc(size * 2))) return "no memory for the prices";
    if (sp_rd(l.at, p, n * sizeof *p)) why = "the game's prices could not be read";
    for (size_t i = 0; i < n && !why; i++) {
        if (i && p[i].item <= p[i - 1].item) why = "the game's prices are not in the order we know";
        if (p[i].item == SP_VIT) vit = (int)i;
        if (p[i].item == SP_PURE) pure = (int)i;
        if (p[i].item < SP_PURE) at = (int)i + 1;
    }
    if (!why && (vit < 0 || !(g_sp.vit = sp_cost(&p[vit])))) why = "the Vitality Manifestick has no price in this copy";
    if (!why && pure >= 0) g_sp.pure = sp_cost(&p[pure]);
    else if (!why && (!g_sps.mem || size > SP_MEM)) lg("Manifesticks in the shops: Pure stays out, %s", g_sps.mem ? "there are more prices than we have room for" : "the game gave no memory for its price");
    else if (!why) {
        memmove(p + at + 1, p + at, (n - at) * sizeof *p);
        p[at] = p[vit + (vit >= at)];
        p[at].item = p[at].item2 = SP_PURE;
        if (sp_wr(g_sps.mem, p, size) || sp_rd(g_sps.mem, p + n + 1, size) || memcmp(p, p + n + 1, size)) why = "our price list could not be written";
        else if (sp_put(db + SP_PRICE_LIST, &l, g_sps.mem, (int)n + 1)) why = "the price list could not be put in";
        else g_sp.pure = g_sp.vit;
    }
    free(p);
    return why;
}
/* everything back as the game had it; a place that holds something else by now is the game's */
static void sp_undo(void) {
    int back = 0, n = (int)g_sps.n;
    while (g_sps.n && !own_gone(g_pid)) {
        const struct sp_slot *t = &g_sps.slot[g_sps.n - 1];
        struct sp_list now;
        if (!sp_rd(t->at, &now, 12) && now.at == t->ours.at) {
            if (sp_swap(t->at, &t->game, 0)) return;
            back++;
        }
        g_sps.n--;
    }
    if (own_gone(g_pid)) return;
    if (n) usleep(SP_SETTLE);                      /* our lists are written anew next time */
    g_sps.used = 0; g_sp.vit = g_sp.pure = 0; sp_keep();
    if (n) lg("Manifesticks in the shops: taken out again, %d of %d places", back, n);
}
/* the shops' data as they are loaded now. NULL = in */
static const char *sp_in(uint64_t shops, uint64_t prices) {
    static const uint32_t sells[3] = { 0x154B9850u, 0x2F2D35E0u, 0x926C187Cu };   /* st_food_drink, st_kiosk, st_convenience_store */
    static struct sp_stock stock[2048]; struct sp_type type[SP_MOST]; struct { struct sp_list types, stock; } h; uint64_t nodes[SP_MOST];
    int seen = 0, places = 0, lists = 0;
    if (sp_rd(shops + 0x10, &h, sizeof h) || sp_all(&h.types, type, sizeof *type, SP_MOST) <= 0 || sp_all(&h.stock, stock, sizeof *stock, 2048) <= 0) return "the game's shops are not as we know them";
    g_sps.shops = shops; g_sps.prices = prices;
    const char *why = sp_prices(prices);
    if (why) return why;
    for (int i = 0; i < h.types.n; i++) {
        if (type[i].type != sells[0] && type[i].type != sells[1] && type[i].type != sells[2]) continue;
        int n = sp_all(&type[i].nodes, nodes, 8, SP_MOST);
        if (n < 0) places = -1;
        for (int k = 0; k < n; k++) sp_walk(nodes[k], 0, g_sp.pure, &seen, &places);
    }
    if (places <= 0) return places ? "a shop's menu is not as we know it" : "no menu has the Driip Vape";
    for (int i = 0; i < h.stock.n; i++) {
        if (stock[i].items.n > SP_MOST) continue;                         /* clothes */
        int r = sp_longer(h.stock.at + i * sizeof *stock + offsetof(struct sp_stock, items), &stock[i].items, 8, g_sp.pure);
        if (r < 0) return "a shop's list could not be made longer";
        if (r) lg("Manifesticks in the shops: stock list %08x has the Driip Vape: %d things in it, %d now", stock[i].list, stock[i].items.n, g_sps.slot[g_sps.n - 1].ours.n);
        lists += r;
    }
    if (!lists) return "no shop has the Driip Vape";
    lg("Manifesticks in the shops: in, %d menu places and %d stock lists; Vitality $%d, Pure %s%d", places, lists, g_sp.vit, g_sp.pure ? "$" : "not sold, ", g_sp.pure);
    return NULL;
}
static void sp_tick(void) {
    static const char in[] = "sold where the Driip Vape is sold", off[] = "Uncensored is off", none[] = "the game's shops are not loaded";
    int on = uc_wanted() && g_cfg[cfg_index("Uncensored")];   /* g_cfg: switched off while the game runs */
    uint64_t shops = 0, prices = 0, file = 0, price_file = 0;
    if (g_sp.pid != g_pid) { memset(&g_sp, 0, sizeof g_sp); g_sp.pid = g_pid; }
    if (!g_own || g_sp.tries >= SP_TRIES || sp_rd(g_base + SP_S, &g_sps, sizeof g_sps)) return;
    if (g_sps.magic != SP_MAGIC) {
        if (!on) return;
        memset(&g_sps, 0, sizeof g_sps); g_sps.magic = SP_MAGIC;
        if (sp_keep()) return;
    }
    /* only data that came from the game's files: the game drops such data as a whole, it never frees a single list of it */
    if (sp_rd(g_base + SP_SHOPS, &shops, 8) || sp_rd(g_base + SP_SHOPS - 8, &file, 8) || sp_rd(g_base + SP_PRICES, &prices, 8) || sp_rd(g_base + SP_PRICES - 8, &price_file, 8)) return;
    if (g_sps.n && (shops != g_sps.shops || prices != g_sps.prices)) {
        lg("Manifesticks in the shops: the game loaded its shops again");
        /* the list that did not change place still has ours in it, and gets the game's back like the rest; the other's place is gone */
        uint32_t k = 0;
        for (uint32_t i = 0; i < g_sps.n; i++) {
            int price = g_sps.slot[i].at == g_sps.prices + SP_PRICE_LIST;
            if (price ? prices == g_sps.prices : shops == g_sps.shops) g_sps.slot[k++] = g_sps.slot[i];
        }
        g_sps.n = k;
        if (sp_keep()) return;
        sp_undo();
        return;                                               /* in again at the next look */
    }
    const char *why = !on ? off : !shops || !prices || !file || !price_file ? none : in;
    if (!on || !shops || !prices) { if (g_sps.n) sp_undo(); }
    else if (why == in) {
        int whole = g_sps.n > 0;
        for (uint32_t i = 0; i < g_sps.n; i++) whole &= sp_stands(&g_sps.slot[i], &g_sps.slot[i].ours);
        if (!whole) {
            sp_undo();
            if (own_gone(g_pid) || g_sps.n) return;
            if ((why = sp_in(shops, prices)) != NULL) { sp_undo(); g_sp.tries++; }
            else why = in;
        }
    }
    if (own_gone(g_pid)) return;
    sp_say(why);
    check_value("Manifesticks in the shops", why == in ? CHECK_OK : g_sp.tries >= SP_TRIES ? CHECK_WRONG : CHECK_WAITS, "%s; %u places changed, Vitality $%d, Pure $%d", why, g_sps.n, g_sp.vit, g_sp.pure);
}
/* own_tick, once our block is there and before Gyro aim takes the place the loader needs: memory for the price list */
static void sp_memory(pid_t pid, uint64_t base) {
    static uint8_t page[0x4000];
    struct sp_state s; uint64_t mm, r = 0; int bad = 0;
    if (!uc_wanted() || phys_rw(base + SP_S, &s, sizeof s, 0) || (s.magic == SP_MAGIC && s.mem)) return;
    if (!(mm = own_mmap(pid))) return;
    uint8_t stub[] = { 0x31, 0xff, 0xbe, 0, 0, 0, 0, 0xba, 3, 0, 0, 0, 0xb9, 0x02, 0x10, 0, 0, 0x49, 0x83, 0xc8, 0xff, 0x45, 0x31, 0xc9,   /* mmap(0, SP_MEM, read and write, private and anonymous, -1, 0) */
                       0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0 };
    static const uint32_t size = SP_MEM;
    memcpy(stub + 3, &size, 4); memcpy(stub + 26, &mm, 8);
    if (own_gone(pid) || phys_rw(base + SP_STUB, stub, sizeof stub, 1) || own_load(pid, base, base + SP_STUB, 0, &r)) return;
    if (!r || r & 0x3FFF || r >> 47) { lg("Manifesticks in the shops: the game gave no memory (%llx)", (unsigned long long)r); return; }
    for (uint32_t o = 0; o < SP_MEM && !bad; o += sizeof page) bad = own_gone(pid) || proc_rw(pid, r + o, page, sizeof page, 1) || phys_rw(r + o, page, 1, 0);
    if (bad) { lg("Manifesticks in the shops: the memory at %llx could not be used", (unsigned long long)r); return; }
    memset(&s, 0, sizeof s); s.magic = SP_MAGIC; s.mem = r;
    if (!own_gone(pid) && !phys_rw(base + SP_S, &s, sizeof s, 1)) lg("Manifesticks in the shops: %u KB at %llx for the price list", SP_MEM >> 10, (unsigned long long)r);
}
#endif
