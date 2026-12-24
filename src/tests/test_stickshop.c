/* stickshop.h: the Manifesticks in the game's shops. The game's data is made here as the game has it, and asked as the game asks it
   (natives 0x6B158D0, 0x6B16B40 and the search of a price, 01.003.001). The code of asm/stick_ask.asm is only noted as put in or not. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include "data_shops.h"
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000; static int g_own = 1, wanted = 1, g_cfg[2] = { 1, 1 }, gone, odd, late, closes, fails, writes, slept, no_mmap; static char logged[1 << 16], checked[256];
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); assert(n < sizeof logged - 600); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
static void check_value(const char *w, int ok, const char *f, ...) { va_list v; int n = sprintf(checked, "%s %d ", w, ok); va_start(v, f); vsnprintf(checked + n, sizeof checked - n, f, v); va_end(v); }
static int own_gone(pid_t p) { (void)p; return gone; }
static int uc_wanted(void) { return wanted; }
static int code_in, code_fails, code_writes;                      /* gSTK: 1 in, 0 not, -1 somebody else's */
#define N_LINES(a) (int)(sizeof(a) / sizeof *(a))
static int live_state(const struct pline *l, int n) { assert(l == gSTK && n == 4); return code_in; }
static int live_write(const struct pline *l, int n, int on) { assert(l == gSTK && n == 4 && on && !code_in && !gone); code_writes++; if (code_fails) return -1; code_in = 1; return 0; }
static int cfg_index(const char *n) { assert(!strcmp(n, "Uncensored")); return 1; }

/* the game */
struct list { void *at; uint16_t n, room; uint32_t pad; };
struct node { uint32_t key, w[5]; struct list kids, items; };
struct item { uint32_t item, w[5]; };
struct type { uint32_t type, pad; struct list nodes, items; };
struct stock { uint32_t list, type; struct list items, never; };
struct price { uint32_t item, pad; uint64_t a; uint32_t item2, pad2; struct list actions; };
struct action { uint32_t action, many; uint64_t a; struct list costs; uint64_t b[2]; };
struct shops { uint64_t vt, b; struct list types, of_type, stock; };
struct prices { uint64_t vt, b[5]; struct list all; };
#define VAPE 0xDBECA8C0u
#define VIT  0x06210773u
#define PURE 0x38586BE1u
#define JOINT 0xA1DE5A95u
#define WATER 0x54A26FADu
#define MANY 25000
struct world {
    struct shops s; struct prices p; struct type type[4]; struct node node[8], *kids[4][2]; struct item in[4][66]; struct stock stock[400]; struct { uint32_t type, pad; struct list items; } of_type[1]; uint32_t pair[6][70][2];
    struct price price[MANY]; struct action act[3], two[2]; uint32_t cost[3][2];
};
static struct world *W, *w2; static struct shops *shops; static struct prices *prices; static uint64_t shops_file, prices_file;
static uint8_t own[0x2000], *mem; static uint64_t pristine_sum;
#define L(p, k) (struct list){ (p), (k), (k), 0 }
static struct world *make(void) {
    struct world *w = calloc(1, sizeof *w); int k = 0;
    static const uint32_t T[4] = { 0x154B9850, 0x15812A9B, 0x2F2D35E0, 0x926C187C };   /* food and drink, guns, kiosk, convenience store */
    w->s.of_type = L(w->of_type, 1); w->of_type[0].type = T[3]; w->of_type[0].items = L(w->pair[4], 1); w->pair[4][0][0] = VAPE;
    w->s.types = L(w->type, 4); w->s.stock = L(w->stock, 400); w->p.all = L(w->price, MANY);
    for (int i = 0; i < 4; i++) {
        w->type[i] = (struct type){ T[i], 0, L(w->kids[i], 1), L(0, 0) }; w->kids[i][0] = &w->node[2 * i]; w->kids[i][1] = &w->node[2 * i + 1];
        w->node[2 * i] = (struct node){ 0x11, { 0 }, L(&w->kids[i][1], 1), L(0, 0) }; w->node[2 * i + 1] = (struct node){ 0x34D76B62, { 7, 8, 9, 1, 0 }, L(0, 0), L(w->in[i], 3) };
        w->in[i][0] = (struct item){ WATER, { 1, 2, 3, 4, 5 } }; w->in[i][1] = (struct item){ VAPE, { 6, 7, 8, 9, 10 } }; w->in[i][2] = (struct item){ JOINT, { 1, 2, 3, 4, 6 } };
    }
    for (int i = 0; i < 400; i++) w->stock[i] = (struct stock){ 0x1000u * (i + 1), T[1], L(w->pair[5], 40), L(0, 0) };
    for (int i = 0; i < 70; i++) w->pair[5][i][0] = 0x1000 + i;
    w->stock[3] = (struct stock){ 0x011C9180, T[2], L(w->pair[0], 1), L(0, 0) }; w->pair[0][0][0] = VAPE;
    w->stock[200] = (struct stock){ 0x848E393D, T[0], L(w->pair[1], 3), L(0, 0) }; w->pair[1][0][0] = WATER; w->pair[1][0][1] = 5; w->pair[1][1][0] = JOINT; w->pair[1][2][0] = VAPE; w->pair[1][2][1] = 77;
    w->stock[399] = (struct stock){ 0xD034B08C, T[0], L(w->pair[2], 1), L(0, 0) }; w->pair[2][0][0] = VAPE;
    w->stock[7] = (struct stock){ 0x2222, T[0], L(w->pair[3], 70), L(0, 0) }; w->pair[3][69][0] = VAPE;     /* too long */
    w->stock[8] = (struct stock){ 0x3333, T[3], L(w->pair[4], 1), L(w->pair[0], 1) };                                                  /* a convenience store: not a counter we know */
    for (int i = 0; i < 3; i++) { w->cost[i][0] = 0x7C407083; w->cost[i][1] = i ? i == 1 ? 5 : 12 : 1; w->act[i] = (struct action){ 0xC96FEC6B, 1, 0, L(w->cost[i], 1), { 0 } }; }
    w->two[0] = (struct action){ 0x3B79583B, 1, 0, L(w->cost[2], 1), { 0 } }; w->two[1] = w->act[1];      /* Vitality has a second action, as in the game; here one that costs something too */
    for (uint32_t i = 0; k < MANY; i++) {
        uint32_t id = i * (0xFFFFFFFFu / MANY) + 3;
        if (k && w->price[k - 1].item < VIT && id > VIT) { w->price[k] = (struct price){ VIT, 0, 9, VIT, 0, L(w->two, 2) }; if (++k == MANY) break; }
        if (k && w->price[k - 1].item < VAPE && id > VAPE) { w->price[k] = (struct price){ VAPE, 0, 9, VAPE, 0, L(&w->act[2], 1) }; if (++k == MANY) break; }
        w->price[k++] = (struct price){ id, 0, 9, id, 0, L(&w->act[0], 1) };
    }
    return w;
}
static uint8_t *at(uint64_t a);
#define AT(l) ((void *)at((uint64_t)(l).at))                    /* a list of ours lies in our block, moved like the game */
static uint64_t sum(const struct world *w) { uint64_t h = 1; for (size_t i = 0; i < sizeof *w / 8; i++) h = h * 1000003 ^ ((const uint64_t *)w)[i]; return h; }
static int sold(uint32_t item, uint32_t list) { struct stock *s = shops->stock.at; for (int i = 0; i < shops->stock.n; i++) if (s[i].list == list) for (int k = 0; k < s[i].items.n; k++) if (((uint32_t (*)[2])AT(s[i].items))[k][0] == item) return 1; return 0; }
static int cost(uint32_t item) {                              /* as the game searches: halves, then a look */
    struct price *l = prices->all.at, *p = l; size_t n = prices->all.n;
    while (n) { size_t h = n / 2; if (p[h].item < item) { p += h + 1; n -= h + 1; } else n = h; }
    if (p == l + prices->all.n || p->item != item) return 0;
    assert(p->item2 == item); struct action *a = p->actions.at; int m = p->actions.n;
    if (m == 2) { assert(a->action == 0x3B79583B && a->costs.n == 1 && ((uint32_t *)a->costs.at)[1] == 12); a++; }
    assert(a->action == 0xC96FEC6B && a->costs.n == 1); uint32_t *c = a->costs.at; assert(c[0] == 0x7C407083); return (int)c[1];
}
/* what asm/stick_ask.asm reads: a stick is seen by the player only while everything it needs stands */
static uint32_t price_of(int k) { uint32_t v; memcpy(&v, own + 0x20 + 4 * k, 4); return v; }
static int seen(void) { return !!price_of(0) + 2 * !!price_of(1); }
/* no reader may ever run past the end of a list, whatever was written last */
static void readers(void) {
    if (odd) return;
    for (int i = 0; i < 4; i++) { struct list *l = &W->node[2 * i + 1].items; struct item *t = AT(*l); for (int k = 0; k < l->n; k++) assert(t[k].item == WATER || t[k].item == VAPE || t[k].item == JOINT || t[k].item == VIT || t[k].item == PURE); assert(t[0].item == WATER && t[1].item == VAPE); }
    assert(sold(VAPE, 0x848E393D) && sold(JOINT, 0x848E393D) && sold(VAPE, 0x011C9180) && !sold(VIT, 0x2222) && !sold(VIT, 0x3000));
    struct price *p = prices->all.at; for (int i = 1; i < prices->all.n; i++) if (p[i].item <= p[i - 1].item) { assert(!"prices out of order"); }
    assert(cost(VAPE) == 12 && cost(VIT) == 5);
    assert(!seen());                                          /* the game's lists change only while no stick is shown */
}
static uint8_t *at(uint64_t a) {
    uint64_t r = a - g_base;
    if (a >= g_base && r < 0x10000000) {
        if (r >= 0xE82C000 && r < 0xE82E000) return own + (r - 0xE82C000);
        if (r == SP_SHOPS) return (uint8_t *)&shops;
        if (r == SP_SHOPS - 8) return (uint8_t *)&shops_file;
        if (r == SP_PRICES) return (uint8_t *)&prices;
        if (r == SP_PRICES - 8) return (uint8_t *)&prices_file;
        fprintf(stderr, "no such place %llx\n", (unsigned long long)r); abort();
    }
    return (uint8_t *)a;
}
static struct list *swaps;                                       /* the game changes this list for one look, when ours has been made */
static uint64_t pointer_at; static size_t pointer_n; static int pointer_slept;
static int read_closes;                                        /* the game closes at this read */
static uint64_t zero_at; static int zeros, right;              /* what is read here comes as zeros, so many times, after it came right so many times */
static uint64_t spoils;                                        /* what is written here arrives wrong, once */
static int phys_rw(uint64_t a, void *p, size_t n, int w) {
    assert(!gone || (!w && ++late < 16));
    if (a >= g_base && a < g_base + 0x10000000 && a - g_base >= 0xE82C000) assert(a - g_base + n <= 0xE82E000);
    if (w) {
        if (fails && !--fails) return -1;
        writes++;
        int ours = (a >= g_base && a < g_base + 0x10000000) || (mem && a >= (uint64_t)mem && a + n <= (uint64_t)mem + (1088 << 10));
        if (!ours) {                                          /* the game's data: a pointer or a count, nothing else, and time between the two */
            assert((n == 8 && !(a & 7)) || (n == 4 && (a & 7) == 0));
            uint64_t rec = n == 8 ? a : a - 8;
            if (pointer_at == rec && pointer_n != n && !pointer_slept) assert(!"pointer and count without a wait between them");
            pointer_at = rec; pointer_n = n; pointer_slept = 0;
            uint64_t v = 0; memcpy(&v, p, n);                 /* ours goes in only when it is noted, for a Leonida after this one */
            if (n == 8 && ((v >= g_base + 0xE82C000 && v < g_base + 0xE82E000) || v == (uint64_t)mem)) {
                const struct { uint64_t head[5]; uint32_t n, used; struct { uint64_t at; struct list game, ours; } slot[12]; } *s = (const void *)own; int noted = 0;
                for (uint32_t i = 0; i < s->n; i++) noted |= s->slot[i].at == rec && (uint64_t)s->slot[i].ours.at == v;
                assert(noted);
            }
        }
        memcpy(at(a), p, n);
        if (spoils && a == spoils) { at(a)[n - 1] ^= 1; spoils = 0; }
        if (!ours) readers();
        if (closes && !--closes) gone = 1;
        return 0;
    }
    if (read_closes && !--read_closes) gone = 1;
    if (swaps && a == (uint64_t)swaps && n == 12) { swaps->n--; memcpy(p, swaps, n); swaps->n++; swaps = NULL; return 0; }
    memcpy(p, at(a), n); if (zeros && a == zero_at && !right--) { right = 0; zeros--; memset(p, 0, n); }
    return 0;
}
static int usleep_(unsigned us) { assert(us >= 10000); slept++; pointer_slept = 1; return 0; }
#define usleep usleep_
static uint64_t load_gives;
static int proc_rw(pid_t p, uint64_t a, void *b, size_t n, int w) { (void)p; assert(w && a >= load_gives && a + n <= load_gives + (1088 << 10)); memcpy((void *)a, b, n); return 0; }
static uint64_t own_mmap(pid_t p) { (void)p; return no_mmap ? 0 : 0x1122334455667788ull; }
static int loads;
static int own_load(pid_t p, uint64_t base, uint64_t fn, uint32_t prot, uint64_t *res) {
    (void)p; (void)prot; assert(base == g_base && fn == g_base + 0xE82C300); loads++;
    static const uint8_t code[] = { 0x31, 0xff, 0xbe, 0, 0, 0x11, 0, 0xba, 3, 0, 0, 0, 0xb9, 2, 0x10, 0, 0, 0x49, 0x83, 0xc8, 0xff, 0x45, 0x31, 0xc9, 0x48, 0xb8, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0xff, 0xe0 };
    assert(!memcmp(own + 0x300, code, sizeof code)); *res = load_gives; return 0;
}
#include "../stickshop.h"

static void fresh(int with_mem) {
    code_in = code_fails = 0;
    if (w2) free(w2);
    if (W) free(W);
    w2 = NULL; W = make(); shops = &W->s; prices = &W->p; shops_file = prices_file = 0x77; memset(own, 0, sizeof own); memset(&g_sp, 0, sizeof g_sp); gone = late = odd = closes = fails = zeros = 0; g_cfg[1] = wanted = 1; logged[0] = 0; pointer_at = 0;
    pristine_sum = sum(W); load_gives = with_mem ? (uint64_t)mem : (uint64_t)-1; loads = 0; sp_memory(g_pid, g_base); assert(loads == 1);
}
static int all_in(int pure) {
    for (int i = 0; i < 4; i++) {
        struct list *l = &W->node[2 * i + 1].items; struct item *t = AT(*l); int guns = i & 1;                 /* and the convenience store */
        if (l->n != (guns ? 3 : 4 + pure) || l->room != l->n) return 0;
        if (!guns) { assert(!memcmp(t, W->in[i], 72) && t[3].item == VIT && !memcmp(t[3].w, W->in[i][1].w, 20)); if (pure) assert(t[4].item == PURE && !memcmp(t[4].w, W->in[i][1].w, 20)); }
    }
    static const uint32_t S[3] = { 0x011C9180, 0x848E393D, 0xD034B08C };
    for (int i = 0; i < 3; i++) if (!sold(VIT, S[i]) || sold(PURE, S[i]) != pure) return 0;
    uint32_t (*e)[2] = AT(W->stock[200].items); assert(e[0][1] == 5 && e[2][1] == 77 && e[3][1] == 77);
    if (sold(VIT, 0x3333) || sold(VIT, 0x2222)) return 0;
    if (pure) {                                               /* both with actions and a price of their own, behind the table */
        struct price *p = prices->all.at; uint8_t *lo = (uint8_t *)&p[MANY + 1], *hi = mem + (1088 << 10), *c[2]; int k = 0;
        for (int i = 0; i <= MANY; i++) if (p[i].item == VIT || p[i].item == PURE) { struct action *a = p[i].actions.at; assert((uint8_t *)a >= lo && (uint8_t *)&a[2] <= hi && p[i].actions.n == 2); c[k++] = a[1].costs.at; }
        assert(k == 2 && c[0] >= lo && c[1] >= lo && c[0] + 8 <= hi && c[1] + 8 <= hi && c[0] != c[1]);
    }
    return code_in == 1 && seen() == 1 + 2 * pure && price_of(0) == 5 && cost(PURE) == (pure ? 5 : 0) && prices->all.n == MANY + pure;
}
int main(void) {
    mem = aligned_alloc(0x4000, 1088 << 10);
    /* in, stays, out */
    fresh(1); sp_tick(); assert(all_in(1) && strstr(logged, "2 menu places and 3 shop lists; Vitality $5, Pure $5") && strstr(checked, "shops 1 sold at the counters") && strstr(checked, "Vitality $5, Pure $5") && code_writes == 1);
    int n = writes; for (int i = 0; i < 5; i++) sp_tick(); assert(writes == n && all_in(1));                    /* nothing written while it stands */
    g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, "taken out again, 6 of 6") && !seen() && code_in && strstr(checked, "shops 2 Uncensored is off")); n = writes; sp_tick(); assert(writes == n);
    g_cfg[1] = 1; sp_tick(); assert(all_in(1) && code_writes == 1);
    /* a Leonida after this one: keeps it, takes no memory again, puts the game's back */
    memset(&g_sp, 0, sizeof g_sp); memset(&g_sps, 0xAA, sizeof g_sps); sp_memory(g_pid, g_base); assert(loads == 1); n = writes; sp_tick(); assert(writes == n && all_in(1)); wanted = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); for (int i = 0; i < 60; i++) { g_cfg[1] = !(i & 1); sp_tick(); assert(i & 1 ? sum(W) == pristine_sum : all_in(1)); }   /* on and off again and again: our block does not fill up */
    /* never on: not one byte */
    fresh(1); memset(own, 0, sizeof own); wanted = 0; n = writes; loads = 0; sp_memory(g_pid, g_base); for (int i = 0; i < 3; i++) sp_tick(); assert(writes == n && !loads && sum(W) == pristine_sum);
    fresh(1); memset(own, 0, sizeof own); gone = 1; late = loads = 0; sp_memory(g_pid, g_base); assert(!late && !loads); gone = 0;   /* the game closed while our block was made: not even a read */
    /* no memory: Vitality alone; and no mmap found */
    fresh(0); n = writes; sp_tick(); assert(writes == n); sp_tick(); assert(all_in(0) && strstr(logged, "Pure stays out, the game gave no memory") && strstr(logged, "Vitality $5, Pure not sold\n")); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); memset(own, 0, sizeof own); no_mmap = 1; loads = 0; sp_memory(g_pid, g_base); no_mmap = 0; assert(!loads); sp_tick(); sp_tick(); assert(all_in(0));
    /* the data did not come from a file, or is not there yet */
    fresh(1); shops_file = 0; n = writes; sp_tick(); assert(sum(W) == pristine_sum && strstr(checked, "2 the game's shops are not loaded")); shops_file = 1; prices_file = 0; sp_tick(); assert(sum(W) == pristine_sum); prices_file = 1; shops = NULL; sp_tick(); assert(strstr(checked, "are not loaded")); shops = &W->s; prices = NULL; sp_tick(); assert(strstr(checked, "are not loaded"));
    prices = &W->p; assert(writes == n + 0); sp_tick(); assert(all_in(1));
    /* the game loads one or both of them again: the old place is not touched, the one that stayed is made whole first */
    for (int k = 1; k < 4; k++) {
        fresh(1); sp_tick(); assert(all_in(1)); w2 = W; W = make(); uint64_t s2 = pristine_sum, before = sum(w2); (void)s2;
        if (k & 1) shops = &W->s; else { free(W); W = w2; w2 = NULL; }
        if (k == 2) { static struct prices p; struct prices *q = &p; *q = (struct prices){ .all = L(W->price, MANY) }; prices = q; }
        else if (k == 3) prices = &W->p;
        logged[0] = 0; n = writes; sp_tick(); assert(writes == n && !strstr(logged, "loaded its shops"));         /* said once: not believed yet */
        if (k == 1) { sp_tick(); assert(prices->all.at == w2->price && prices->all.n == MANY); }              /* prices stayed: back */
        else { sp_tick(); if (k == 3) assert(sum(w2) == before); else for (int i = 0; i < 4; i++) assert(W->node[2 * i + 1].items.at == W->in[i]); }
        assert(strstr(logged, "loaded its shops again")); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick();
        for (int i = 0; i < 4; i++) assert(W->node[2 * i + 1].items.at == W->in[i]);
        assert(prices->all.n == MANY);
        if (k == 1) { free(W); W = w2; w2 = NULL; }
        if (k == 2) prices = &W->p;
    }
    /* one wrong read of our own state or of a pointer: nothing is written, nothing forgotten; the same for a Leonida after this one, which knows nothing yet */
    for (int k = 0; k < 8; k++) {
        const uint64_t A[4] = { g_base + SP_S, g_base + SP_SHOPS, g_base + SP_PRICES, g_base + SP_SHOPS - 8 };
        fresh(1); sp_tick(); assert(all_in(1)); if (k > 3) memset(&g_sp, 0, sizeof g_sp);
        n = writes; zero_at = A[k & 3]; zeros = 1; sp_tick(); assert(!zeros && writes == n && all_in(1)); sp_tick(); assert(writes == n && all_in(1) && !g_sp.tries);
        zeros = 1; sp_tick(); sp_tick(); zeros = 1; sp_tick(); assert(writes == n && all_in(1)); sp_tick(); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    }
    fresh(1); sp_tick(); zero_at = g_base + SP_S; zeros = 9; n = writes; for (int i = 0; i < 9; i++) sp_tick(); assert(!zeros && writes == n && all_in(1));   /* our state was there: however long it is not to be read */
    /* another Leonida in the same game gets the memory the first one did not: its notes stay, so everything goes back */
    fresh(0); sp_tick(); sp_tick(); assert(all_in(0)); memset(&g_sp, 0, sizeof g_sp); load_gives = (uint64_t)mem; sp_memory(g_pid, g_base); assert(loads == 2); n = writes; sp_tick(); assert(writes == n && all_in(0));
    g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, "5 of 5 places")); g_cfg[1] = 1; sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    /* the same one reads the state wrong at first: it keeps the memory that is noted */
    fresh(1); sp_tick(); memset(&g_sp, 0, sizeof g_sp); uint8_t *more = aligned_alloc(0x4000, 1088 << 10); load_gives = (uint64_t)more; zero_at = g_base + SP_S; zeros = 1; n = writes; logged[0] = 0; sp_memory(g_pid, g_base); assert(loads == 2 && !strstr(logged, "KB at")); free(more); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    /* a second one that gets memory, but reads the state wrong when it notes it: the notes stay, Pure is not sold */
    fresh(0); sp_tick(); sp_tick(); assert(all_in(0)); memset(&g_sp, 0, sizeof g_sp); load_gives = (uint64_t)mem; zero_at = g_base + SP_S; right = zeros = 1; n = writes; logged[0] = 0; sp_memory(g_pid, g_base);
    assert(loads == 2 && !zeros && !strstr(logged, "KB at")); sp_tick(); assert(all_in(0)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, "5 of 5 places"));
    /* the game closes at any write: nothing after it (phys_rw asserts), going in and going out */
    for (int k = 1; k < 60; k++) { fresh(1); closes = k; checked[0] = 0; sp_tick(); if (gone) assert(!checked[0]); if (!gone) { closes = 0; break; } assert(k < 59); }
    for (int k = 1; k < 60; k++) { fresh(1); sp_tick(); g_cfg[1] = 0; closes = k; checked[0] = 0; sp_tick(); if (gone) assert(!checked[0]); if (!gone) { closes = 0; break; } assert(k < 59); }
    /* at any read: soon noticed (phys_rw counts the reads after it) */
    for (int k = 1; k < 200; k++) { fresh(1); for (int i = 20; i < 60; i++) W->stock[i].type = 0x154B9850; read_closes = k; sp_tick(); if (!gone) { read_closes = 0; break; } assert(k < 199); }
    /* the way back fails half way: nothing new is put in on top of it, the next look goes on */
    fresh(1); sp_tick(); W->node[1].items.n = 3; fails = 2; logged[0] = 0; sp_tick(); assert(!fails && !seen() && !g_sp.tries && !strstr(logged, "in, ")); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    /* any one write fails: at the next looks it is in, and out again without a trace */
    for (int k = 1; k < 60; k++) { fresh(1); fails = k; sp_tick(); int end = fails > 0; fails = 0; sp_tick(); sp_tick(); assert(all_in(1)); g_cfg[1] = 0; fails = k; sp_tick(); fails = 0; sp_tick(); assert(sum(W) == pristine_sum); if (end) break; assert(k < 59); }
    /* somebody else changes a place: his stays */
    fresh(1); sp_tick(); static struct item his[2] = { { WATER, { 0 } }, { VAPE, { 0 } } }; W->node[1].items = L(his, 2); g_cfg[1] = 0; sp_tick(); assert(W->node[1].items.at == his && strstr(logged, "5 of 6 places"));
    /* a shop that has a stick already gets the other one only */
    fresh(1); W->pair[2][1][0] = VIT; W->stock[399].items.n = 2; sp_tick(); assert(W->stock[399].items.n == 3 && all_in(1));
    fresh(1); W->pair[2][1][0] = PURE; W->pair[2][2][0] = VIT; W->stock[399].items.n = 3; sp_tick(); assert(W->stock[399].items.at == W->pair[2]);
    /* somebody else's list with our count, or our list with his: put in again whole */
    fresh(1); sp_tick(); W->node[1].items.n = 3; sp_tick(); assert(all_in(1)); W->node[1].items = L(his, 2); W->node[1].items.n = 5; W->in[0][0].w[0]++; W->node[1].items.at = W->in[0]; W->node[1].items.n = 3; sp_tick(); W->in[0][0].w[0]--; assert(W->node[1].items.n == 5);
    /* the game changes a list while we look at it: left alone; more places than we can note: nothing stays half done */
    fresh(1); swaps = &W->stock[200].items; sp_tick(); assert(!swaps && sum(W) == pristine_sum); sp_tick(); assert(all_in(1) && sold(VIT, 0x848E393D)); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    fresh(1); for (int i = 20; i < 40; i++) { W->stock[i].type = 0x154B9850; W->stock[i].items = L(W->pair[0], 1); } pristine_sum = sum(W); for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && strstr(logged, "could not be made longer") && g_sp.tries == 5);
    /* what we wrote reads back wrong: out again, and in at the next look */
    for (int k = 0; k < 2; k++) { fresh(1); spoils = k ? (uint64_t)mem : g_base + 0xE82C400; sp_tick(); assert(!spoils && sum(W) == pristine_sum && !seen() && strstr(logged, k ? "our price list could not" : "menu is not as")); sp_tick(); assert(all_in(1)); }
    /* more than the block has room for: nothing past its end (phys_rw asserts), nothing stays half done */
    fresh(1); for (int i = 0; i < 4; i += 2) { for (int k = 3; k < 64; k++) W->in[i][k] = (struct item){ WATER, { 0 } }; W->node[2 * i + 1].items = L(W->in[i], 64); }
    W->pair[3][0][0] = VAPE; for (int i = 20; i < 26; i++) { W->stock[i].type = 0x154B9850; W->stock[i].items = L(W->pair[3], 64); } pristine_sum = sum(W); sp_tick(); assert(seen() == 3); g_cfg[1] = 0; sp_tick(); assert(sum(W) == pristine_sum);
    g_cfg[1] = 1; for (int i = 0; i < 3; i++) W->stock[i < 2 ? 3 + 197 * i : 399].items = L(W->pair[3], 64); pristine_sum = sum(W); odd = 1; for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !seen() && strstr(logged, "could not be made longer"));
    /* a copy where Pure has a price: not one we know */
    fresh(1); for (int i = 0; i < MANY; i++) if (W->price[i].item > PURE) { W->price[i - 1] = (struct price){ PURE, 0, 9, PURE, 0, L(&W->act[2], 1) }; break; } pristine_sum = sum(W); sp_tick(); assert(prices->all.at == W->price && sum(W) == pristine_sum && !seen() && strstr(logged, "Pure Manifestick has a price already"));
    /* the code: another build's is left alone, and one that cannot be written ends it after five looks; nothing of the lists is touched, no stick is seen */
    fresh(1); code_in = -1; code_writes = 0; for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !seen() && !code_writes && g_sp.tries == 5 && strstr(logged, "another mod's"));
    fresh(1); code_fails = 1; code_writes = 0; for (int i = 0; i < 9; i++) sp_tick(); assert(sum(W) == pristine_sum && !seen() && code_writes == 5 && strstr(logged, "could not be written"));
    /* nothing of it is as we know it: no write into the game, told once, given up after five looks */
    for (int k = 0; k < 12; k++) {
        fresh(1); odd = 1; const char *why;
        switch (k) {
        case 0: W->price[500].item = W->price[499].item; why = "not in the order"; break;
        case 1: for (int i = 0; i < MANY; i++) if (W->price[i].item == VIT) W->price[i].item--; why = "no price in this copy"; break;
        case 2: W->cost[1][0] = 5; why = "no price in this copy"; break;
        case 3: W->p.all.n = 10; why = "prices are not as"; break;
        case 4: W->s.types.n = 0; why = "shops are not as"; break;
        case 5: W->s.stock.n = 4000; why = "shops are not as"; break;
        case 6: W->kids[2][1] = NULL; why = "menu is not as"; break;
        case 7: W->kids[0][1] = &W->node[0]; why = "menu is not as"; break;                                     /* a ring */
        case 11: W->two[1].costs.n = 2; why = "no price in this copy"; break;
        case 10: W->node[1].items.at = (uint8_t *)W->in[0] + 2; why = "menu is not as"; break;
        case 8: for (int i = 0; i < 4; i++) W->in[i][1].item = WATER; why = "no menu has"; break;
        default: W->pair[0][0][0] = W->pair[1][2][0] = W->pair[2][0][0] = WATER; why = "no shop has"; break;
        }
        uint64_t s = sum(W); for (int i = 0; i < 9; i++) sp_tick();
        assert(sum(W) == s && !seen() && strstr(logged, why) && strstr(checked, "shops 0") && g_sp.tries == 5); n = writes; sp_tick(); assert(writes == n);
    }
    /* the next game is looked at anew; a block with something else in it is not believed */
    g_pid = 2; w2 = W; W = make(); shops = &W->s; prices = &W->p; odd = 0; sp_tick(); assert(all_in(1)); g_pid = 1;
    fresh(0); memset(own, 0x55, 0x300); sp_tick(); sp_tick(); assert(all_in(0));
    puts("in and out, a second Leonida, loads, a closed game, failed writes, other data: ok");
    return 0;
}
