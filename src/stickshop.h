/* Uncensored, the two Manifesticks in the game's shops. No shop has them; the shops that sell the Driip Vape over a counter sell them too while
   the option is on. Nothing of the game's data is written over: a list gets a longer copy in memory of ours, and the list's {pointer, how many}
   is pointed there. Off: the game's own pointer is put back.
     menu places   the shop types' menus: a node's items, 0x18 each. The new entries are the vape's with another item number
     shops' lists  what one shop has: {item, menu place}, 8 each
     prices        every price of the game, sorted by item, 0x28 each. Vitality is in it ($5), Pure is not
   The game reads these tables again at each question, mostly the pointer first, but one reader of the prices takes the count first. The order here
   is right for both: ours has the game's own entries first (lists), the pointer goes in before the longer count, and out after it. The prices are 1 MB: sp_memory asks the game's own mmap for that,
   on the pad thread, right after our block is made. Without it Vitality is sold for the game's price and Pure is not.
   That a stick may be shown and bought at all is said by asm/stick_ask.asm, as long as its price in sp_state is not 0. It is written last and
   taken out first, so whatever fails before that is not seen by anybody. The game's own flags of the sticks stay 0: they go into the save.
   Included by vipatch.c after uncensored.h, which calls sp_tick once a second. */
#ifndef LEONIDA_STICKSHOP_H
#define LEONIDA_STICKSHOP_H
#include "data_shops.h"

#define SP_S      0xE82C000u                       /* struct sp_state */
#define SP_STUB   0xE82C300u                       /* the call of mmap, 64 B */
#define SP_PRICE  0xE82C020u                       /* sp_state.price, read by asm/stick_ask.asm */
#define SP_LISTS  0xE82C400u                       /* our longer lists */
#define SP_END    0xE82E000u                       /* caves:ignore: exclusive upper bound */
#define SP_MAGIC  0x504f48534b495453ull            /* "STIKSHOP" */
#define SP_MEM    (1088u << 10)                   /* room for 27840 prices */
#define SP_PRICE_LIST 0x30                         /* in the price data */
#define SP_VAPE   0xDBECA8C0u
#define SP_VIT    0x06210773u
#define SP_PURE   0x38586BE1u
#define SP_VIT_COSTS  5                            /* dollars. The game's own price for Vitality is 5, the vape is 12 */
#define SP_PURE_COSTS 5
#define SP_CASH   0x7C407083u
#define SP_BUY    0xC96FEC6Bu                      /* cost_shop_default */
#define SP_ACTIONS 8
#define SP_SLOTS  12
#define SP_MOST   64                               /* a longer list is not one we know */
#define SP_TRIES  5
#define SP_SETTLE 20000                            /* us between pointer and count: whoever read the one has read the other by then */
struct sp_list { uint64_t at; uint16_t n, room; uint32_t pad; };   /* the game's {pointer, how many, room} */
struct sp_slot { uint64_t at; struct sp_list game, ours; };        /* where it stands, what stood there, what we put */
struct sp_state { uint64_t magic, mem, shops, prices; uint32_t price[2], n, used; struct sp_slot slot[SP_SLOTS]; };   /* price: what Vitality and Pure are sold for now, 0 = not sold */
struct sp_node { uint32_t key, w[5]; struct sp_list kids, items; };
struct sp_item { uint32_t item, w[5]; };
struct sp_type { uint32_t type, pad; struct sp_list nodes, items; };
struct sp_shop { uint32_t list, type; struct sp_list items, never; };          /* besides what its type has, and what of that it does not have */
struct sp_price { uint32_t item, pad; uint64_t a; uint32_t item2, pad2; struct sp_list actions; };
struct sp_action { uint32_t action, many; uint64_t a; struct sp_list costs; uint64_t b[2]; };
struct sp_own { struct sp_action action[SP_ACTIONS]; uint32_t cost[2]; };       /* ours, behind our price table: the actions and the price of a stick */
_Static_assert(sizeof(struct sp_state) <= SP_STUB - SP_S && SP_S + offsetof(struct sp_state, price) == SP_PRICE && sizeof(struct sp_node) == 0x38 && sizeof(struct sp_item) == 0x18 && sizeof(struct sp_type) == 0x28 &&
               sizeof(struct sp_shop) == 0x28 && sizeof(struct sp_price) == 0x28 && sizeof(struct sp_action) == 0x30, "the game's shop data");
static struct { pid_t pid; const char *said; int tries, had, none; uint64_t shops, prices; } g_sp;   /* tries: that failed in this game; had: our state was there; none: looks without it; shops, prices: at the last look */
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
/* the action that sells an item for cash; its index, -1 = none */
static int sp_sale(const struct sp_action *a, int n, uint32_t cost[2]) {
    for (int i = 0; i < n; i++)
        if (a[i].action == SP_BUY && a[i].costs.n == 1 && !sp_rd(a[i].costs.at, cost, 8) && cost[0] == SP_CASH) return i;
    return -1;
}
/* the prices: a copy of the whole table with Pure in it, both sticks with our price. price = what they will cost. NULL = ok */
static const char *sp_prices(uint64_t db, uint32_t price[2]) {
    static const uint32_t item[2] = { SP_VIT, SP_PURE }, costs[2] = { SP_VIT_COSTS, SP_PURE_COSTS };
    struct sp_list l; struct sp_price *p; struct sp_action act[SP_ACTIONS]; uint32_t cost[2]; const char *why = NULL; int vit = -1, pure = -1, at = 0, sale = 0, na = 0;
    if (sp_rd(db + SP_PRICE_LIST, &l, sizeof l) || !l.at || l.at & 7 || l.n < 1000) return "the game's prices are not as we know them";
    size_t n = l.n, table = (n + 1) * sizeof *p, size = table + 2 * sizeof(struct sp_own);
    if (!(p = calloc(2, size))) return "no memory for the prices";
    if (sp_rd(l.at, p, n * sizeof *p)) why = "the game's prices could not be read";
    for (size_t i = 0; i < n && !why; i++) {
        if (i && p[i].item <= p[i - 1].item) why = "the game's prices are not in the order we know";
        if (p[i].item == SP_VIT) vit = (int)i;
        if (p[i].item == SP_PURE) pure = (int)i;
        if (p[i].item < SP_PURE) at = (int)i + 1;
    }
    if (!why && (vit < 0 || (na = sp_all(&p[vit].actions, act, sizeof *act, SP_ACTIONS)) <= 0 || (sale = sp_sale(act, na, cost)) < 0)) why = "the Vitality Manifestick has no price in this copy";
    else if (!why && pure >= 0) why = "the Pure Manifestick has a price already";
    else if (!why && (!g_sps.mem || size > SP_MEM)) {
        lg("Manifesticks in the shops: Pure stays out, %s", g_sps.mem ? "there are more prices than we have room for" : "the game gave no memory for its price");
        price[0] = cost[1];
    } else if (!why) {
        struct sp_own *o = (struct sp_own *)((uint8_t *)p + table);
        memmove(p + at + 1, p + at, (n - at) * sizeof *p);
        p[at] = p[vit];                                                       /* Vitality's number is the smaller one: it has not moved */
        p[at].item = p[at].item2 = SP_PURE;
        for (int k = 0; k < 2; k++) {
            uint64_t to = g_sps.mem + table + k * sizeof *o;
            memcpy(o[k].action, act, na * sizeof *act);
            o[k].cost[0] = SP_CASH; o[k].cost[1] = price[k] = costs[k];
            o[k].action[sale].costs.at = to + offsetof(struct sp_own, cost);
            p[item[k] == SP_VIT ? vit : at].actions.at = to;
        }
        if (sp_wr(g_sps.mem, p, size) || sp_rd(g_sps.mem, (uint8_t *)p + size, size) || memcmp(p, (uint8_t *)p + size, size)) why = "our price list could not be written";
        else if (sp_put(db + SP_PRICE_LIST, &l, g_sps.mem, (int)n + 1)) why = "the price list could not be put in";
    }
    free(p);
    return why;
}
/* everything back as the game had it; a place that holds something else by now is the game's */
static void sp_undo(void) {
    int back = 0, n = (int)g_sps.n;
    g_sps.price[0] = g_sps.price[1] = 0;           /* first of all nobody sees a stick any more */
    if (sp_keep()) return;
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
    g_sps.used = 0; sp_keep();
    if (n) lg("Manifesticks in the shops: taken out again, %d of %d places", back, n);
}
/* the code that answers for the sticks; it stays in until the game ends and changes nothing while they are not sold. NULL = in */
static const char *sp_code(void) {
    int in = live_state(gSTK, N_LINES(gSTK));
    if (in < 0) return "another Leonida build's code is in this game, or another mod's";
    if (in || (!own_gone(g_pid) && !live_write(gSTK, N_LINES(gSTK), 1))) return NULL;
    return "the code that says that they may be sold could not be written";
}
/* the shops' data as they are loaded now. NULL = in */
static const char *sp_in(uint64_t shops, uint64_t prices) {
    static const uint32_t sells[2] = { 0x154B9850u, 0x2F2D35E0u };   /* st_food_drink, st_kiosk */
    static struct sp_shop shop[2048]; struct sp_type type[SP_MOST]; struct { struct sp_list types, of_type, shops; } h; uint64_t nodes[SP_MOST];
    int seen = 0, places = 0, lists = 0; uint32_t price[2] = { 0, 0 };
    if (sp_rd(shops + 0x10, &h, sizeof h) || sp_all(&h.types, type, sizeof *type, SP_MOST) <= 0 || sp_all(&h.shops, shop, sizeof *shop, 2048) <= 0) return "the game's shops are not as we know them";
    g_sps.shops = shops; g_sps.prices = prices;
    const char *why = sp_code();
    if (why || (why = sp_prices(prices, price))) return why;
    for (int i = 0; i < h.types.n; i++) {
        if (type[i].type != sells[0] && type[i].type != sells[1]) continue;
        int n = sp_all(&type[i].nodes, nodes, 8, SP_MOST);
        if (n < 0) places = -1;
        for (int k = 0; k < n; k++) sp_walk(nodes[k], 0, price[1] != 0, &seen, &places);
    }
    if (places <= 0) return places ? "a shop's menu is not as we know it" : "no menu has the Driip Vape";
    for (int i = 0; i < h.shops.n; i++) {
        if ((shop[i].type != sells[0] && shop[i].type != sells[1]) || shop[i].items.n > SP_MOST) continue;
        int r = sp_longer(h.shops.at + i * sizeof *shop + offsetof(struct sp_shop, items), &shop[i].items, 8, price[1] != 0);
        if (r < 0) return "a shop's list could not be made longer";
        if (r) lg("Manifesticks in the shops: shop list %08x has the Driip Vape: %d things in it, %d now", shop[i].list, shop[i].items.n, g_sps.slot[g_sps.n - 1].ours.n);
        lists += r;
    }
    if (!lists) return "no shop has the Driip Vape";
    memcpy(g_sps.price, price, sizeof price);
    if (sp_keep()) return "the prices could not be noted";
    char pure[16] = "not sold";
    if (price[1]) snprintf(pure, sizeof pure, "$%u", price[1]);
    lg("Manifesticks in the shops: in, %d menu places and %d shop lists; Vitality $%u, Pure %s", places, lists, price[0], pure);
    return NULL;
}
static void sp_tick(void) {
    static const char in[] = "sold at the counters with the Driip Vape: Basic Beach, The Lock Box", off[] = "Uncensored is off", none[] = "the game's shops are not loaded";
    int on = uc_wanted() && g_cfg[cfg_index("Uncensored")];   /* g_cfg: switched off while the game runs */
    uint64_t shops = 0, prices = 0, file = 0, price_file = 0;
    if (g_sp.pid != g_pid) { memset(&g_sp, 0, sizeof g_sp); g_sp.pid = g_pid; }
    if (!g_own || g_sp.tries >= SP_TRIES || sp_rd(g_base + SP_S, &g_sps, sizeof g_sps)) return;
    if (g_sps.magic != SP_MAGIC) {
        if (!on || g_sp.had || !g_sp.none++) return;          /* one wrong read must not cost us the notes of what was changed */
        memset(&g_sps, 0, sizeof g_sps); g_sps.magic = SP_MAGIC;
        if (sp_keep()) return;
    }
    g_sp.had = 1;
    /* only data that came from the game's files: the game drops such data as a whole, it never frees a single list of it */
    if (sp_rd(g_base + SP_SHOPS, &shops, 8) || sp_rd(g_base + SP_SHOPS - 8, &file, 8) || sp_rd(g_base + SP_PRICES, &prices, 8) || sp_rd(g_base + SP_PRICES - 8, &price_file, 8)) return;
    int again = shops == g_sp.shops && prices == g_sp.prices;
    g_sp.shops = shops; g_sp.prices = prices;
    if (g_sps.n && (shops != g_sps.shops || prices != g_sps.prices)) {
        if (!again) return;                                   /* only what two looks in a row say */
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
    check_value("Manifesticks in the shops", why == in ? CHECK_OK : g_sp.tries >= SP_TRIES ? CHECK_WRONG : CHECK_WAITS, "%s; %u places changed, Vitality $%u, Pure $%u", why, g_sps.n, g_sps.price[0], g_sps.price[1]);
}
/* own_tick, once our block is there and before Gyro aim takes the place the loader needs: memory for the price list */
static void sp_memory(pid_t pid, uint64_t base) {
    static uint8_t page[0x4000];
    struct sp_state s; uint64_t mm, r = 0; int bad = 0, had;
    if (!uc_wanted() || own_gone(pid) || phys_rw(base + SP_S, &s, sizeof s, 0) || (s.magic == SP_MAGIC && s.mem)) return;
    had = s.magic == SP_MAGIC;
    if (!(mm = own_mmap(pid))) return;
    uint8_t stub[] = { 0x31, 0xff, 0xbe, 0, 0, 0, 0, 0xba, 3, 0, 0, 0, 0xb9, 0x02, 0x10, 0, 0, 0x49, 0x83, 0xc8, 0xff, 0x45, 0x31, 0xc9,   /* mmap(0, SP_MEM, read and write, private and anonymous, -1, 0) */
                       0x48, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xe0 };
    static const uint32_t size = SP_MEM;
    memcpy(stub + 3, &size, 4); memcpy(stub + 26, &mm, 8);
    if (own_gone(pid) || phys_rw(base + SP_STUB, stub, sizeof stub, 1) || own_load(pid, base, base + SP_STUB, 0, &r)) return;
    if (!r || r & 0x3FFF || r >> 47) { lg("Manifesticks in the shops: the game gave no memory (%llx)", (unsigned long long)r); return; }
    for (uint32_t o = 0; o < SP_MEM && !bad; o += sizeof page) bad = own_gone(pid) || proc_rw(pid, r + o, page, sizeof page, 1) || phys_rw(r + o, page, 1, 0);
    if (bad) { lg("Manifesticks in the shops: the memory at %llx could not be used", (unsigned long long)r); return; }
    /* looked at once more: a Leonida before this one that got no memory has noted what it changed */
    if (own_gone(pid) || phys_rw(base + SP_S, &s, sizeof s, 0)) return;
    if (s.magic != SP_MAGIC && had) return;                    /* read wrong: no memory costs us Pure, a blank state all its notes */
    if (s.magic != SP_MAGIC) { memset(&s, 0, sizeof s); s.magic = SP_MAGIC; }
    if (s.mem) return;                                         /* the first look was wrong: it has some */
    s.mem = r;
    if (!own_gone(pid) && !phys_rw(base + SP_S, &s, sizeof s, 1)) lg("Manifesticks in the shops: %u KB at %llx for the price list", SP_MEM >> 10, (unsigned long long)r);
}
#endif
