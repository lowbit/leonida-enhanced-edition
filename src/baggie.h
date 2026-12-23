/* Uncensored, the workaround for the Coke Baggie: the payload's side of baggie/baggie.c. uncensored.h calls baggie_tick once a second
   while the game shows the items; that call is all the option knows of it. Included by vipatch.c. */
#ifndef LEONIDA_BAGGIE_H
#define LEONIDA_BAGGIE_H
#include "data_baggie.h"

#if BAGGIE_ACTION
#include <sys/stat.h>
#include "data_baggie_anim.h"
#define BG_LINES gBGA, N_LINES(gBGA)
#else
#define BG_LINES gBG, N_LINES(gBG)
#endif
#define BG_S 0xE817000u
struct bg_state {                                  /* baggie/baggie.c struct state */
    uint32_t frames, frame, ped, owed_at;
    uint64_t ticks; int32_t count; uint32_t wheel, wheel_at, uses, gone, unused;
    uint32_t until, ms; float drain; uint32_t due, waits, bar, points, ask;
    uint32_t given, by_game, unread, ended, why;
    float before, by_game_to, after, refill, health, stamina, stamina_full, hp, hp_after, wanted, lost, stamina_after; uint32_t look;
    uint64_t inventory;
    int32_t count_before, count_after; uint32_t unseen, back;
    float own; uint32_t own_at, untold, use_at, owing; float paid[8]; uint32_t took_at, took, fresh, given_back, paying; float price_was, price_back, price_left;
#if BAGGIE_ACTION
    uint32_t item, action, key, moment, limit, now, move, asking, runs, since, stopped, stuck, started, refused, not_now, stops, ran;
#endif
};
_Static_assert(offsetof(struct bg_state, until) == 0x30 && offsetof(struct bg_state, given) == 0x50 && sizeof(struct bg_state) == (BAGGIE_ACTION ? 0x148 : 0x108), "baggie.c struct state");
static const char *const BG_WHY[] = { "?", "the time is up", "another character, a respawn or a loaded save", "the player died", "the game gives one itself" };
static struct {                                    /* the game this belongs to; 1 = in, -1 = not possible (told); as last read */
    pid_t pid; int in; struct bg_state s;
    int owned, told;                               /* baggies in the player's bag, -1 = not known now; the number the log knows */
    int rest;                                      /* ticks until the next count without a reason */
    uint32_t since; int differs, missed, counted;  /* frames when owned and count began to differ; they do; owned and count once they stayed different */
} g_bg;

/* How many baggies the bag of the player holds, without the game's count function that our code in the game calls: only so can it be seen that
   the code counts wrong and would never notice a use. Inventory +0x78 = the character's bag; a bag: +8 its stacks, +0x10 how many;
   -1 = not to be read */
#define BG_SLOT 0xDFB35A06u                        /* smokes and drugs */
#define BG_ITEM 0x86C4F67Du
#define BG_LOOKS 64                                /* our code looks at the count every 32 frames at least */
static int bg_owned(uint64_t inventory) {          /* some 110 reads */
    static uint64_t stack[512];
    struct { uint8_t a[0x18]; uint64_t many; uint8_t b[0x18]; uint64_t item; uint32_t slot, flags; } s;
    struct { uint64_t stacks; uint16_t n; } bag;
    uint64_t at; uint32_t id, all = 0;
    if (phys_rw(inventory + 0x78, &at, sizeof at, 0) || !at || phys_rw(at + 8, &bag, sizeof bag, 0) || bag.n > 512) return -1;
    if (bag.n && phys_rw(bag.stacks, stack, bag.n * 8u, 0)) return -1;
    for (int i = 0; i < bag.n; i++) {
        if (i % 8 == 0 && proc_cr3(g_pid) != g_cr3) return -1;   /* the game is gone, its page tables with it */
        if (phys_rw(stack[i], &s, sizeof s, 0)) return -1;
        if (s.slot != BG_SLOT || !s.item) continue;
        if (phys_rw(s.item + 8, &id, sizeof id, 0)) return -1;
        if (id == BG_ITEM) all += (uint32_t)s.many;
    }
    return (int)all;
}
static void bg_count(const struct bg_state *s) {   /* does our code see what the player owns? Every 10 s, and at once when there is a reason */
    if (g_bg.owned >= 0 && !g_bg.differs && s->count == g_bg.s.count && g_bg.rest) { g_bg.rest--; return; }
    g_bg.rest = 9;
    int owned = s->inventory && s->count >= 0 ? bg_owned(s->inventory) : -1, differs = owned >= 0 && owned != s->count;
    if (!differs || !g_bg.differs || owned != g_bg.owned) g_bg.since = s->frames;
    g_bg.differs = differs;
    g_bg.owned = owned;
    if (differs && s->frames - g_bg.since > BG_LOOKS && g_bg.missed == g_bg.counted) {
        g_bg.missed = owned; g_bg.counted = s->count;
        lg("Coke Baggie: WRONG, the player owns %d and our code counts %d: a use is not noticed", owned, s->count);
    }
    if (owned >= 0 && !differs && owned != g_bg.told) lg("Coke Baggie: the player owns %d, our code counts %d", g_bg.told = owned, s->count);
}

static void bg_log(const struct bg_state *s, const struct bg_state *was) {
    if (s->uses != was->uses) lg("Coke Baggie: use %u noticed, %d left; the game's drain factor before it %.3f", s->uses, s->count, s->before);
    if (s->gone != was->gone) lg("Coke Baggie: %u taken out without a wheel (sold, dropped or by a mission), no effect", s->gone - was->gone);
    if (s->unseen != was->unseen) lg("Coke Baggie: %u gone while our code did not look (a break of over 1 s, a pause, or just before the wheel): perhaps a use, no effect", s->unseen - was->unseen);
    if (s->back != was->back) lg("Coke Baggie: the count is up again a second later, so that was no use: no effect");
    if (s->unread != was->unread) lg("Coke Baggie: NO EFFECT given, its records in the game's data are missing or not as expected");
    if (s->took_at != was->took_at) lg("Coke Baggie: the game's script took the price of %u itself, health %.0f to %.0f; %.0f of that is ours given back", s->took, s->price_was, s->price_left, s->price_back);
    if (s->by_game != was->by_game) lg("Coke Baggie: the game gave its own effect, drain factor %.3f to %.3f: ours stays out", s->before, s->by_game_to);
    if (s->given != was->given && s->hp_after < 0) lg("Coke Baggie: effect %u given; its numbers were not read, the player died or changed in that moment", s->given);
    else if (s->given != was->given) {
        lg("Coke Baggie: effect %u given for %u s: stamina %.1f to %.1f of %.1f, drain factor %.3f instead of %.3f, health %.0f to %.0f (records: "
           "refill %.0f, health %.0f)", s->given, s->ms / 1000, s->stamina, s->stamina_after, s->stamina_full,
           s->drain, s->before, s->hp, s->hp_after, s->refill, s->health);
    }
    if (s->ended != was->ended)
        lg("Coke Baggie: effect over (%s): stamina lost %.1f where the game took %.1f, drain factor in it %.3f; now the game's %.3f",
           BG_WHY[s->why < sizeof BG_WHY / sizeof BG_WHY[0] ? s->why : 0], s->lost, s->wanted, s->wanted > 0 ? s->lost / s->wanted : 1.0f, s->after);
}
#if BAGGIE_ACTION
/* Whose action the player plays when he uses a baggie: `item` in his hand (the baggie has no model: nothing), the action the game picks by `key`,
   the effect after `moment` ms. The first is meant for the players; until one has been chosen on the console each use takes the next, and
   /data/leonida-ee/anim.txt with their numbers plays those one after another, no baggie needed. */
static const struct { const char *name; uint32_t item, key, moment; } BG_ACTIONS[] = {
    { "pills, empty hand",             BG_ITEM,     0x995F2F8D, 1300 },
    { "vape, empty hand",              BG_ITEM,     0x731E643F, 1500 },
    { "the baggie's own",              BG_ITEM,     0x51A934CE, 1500 },
    { "Adrenaline, empty hand",        BG_ITEM,     0x515B8AA4, 1300 },
    { "Energy Bar, empty hand",        BG_ITEM,     0x208050A0, 1500 },
    { "pills, with Zombix",            0x2D06662E,  0x995F2F8D, 1300 },
};
#define BG_LIMIT_MS 7000
#define BG_ACTION_AT(field) (g_base + BG_S + offsetof(struct bg_state, field))
static struct { int pick, plays, put, n, at, wait; int list[32]; time_t file; } g_ba;   /* the next one, the last one asked for; it is in the game; the numbers of anim.txt, seconds until the next of them */
static void bg_pick(int k) {
    uint32_t v[5] = { BG_ACTIONS[k].item, 0, BG_ACTIONS[k].key, BG_ACTIONS[k].moment, BG_LIMIT_MS };
    g_ba.put = !phys_rw(BG_ACTION_AT(item), v, sizeof v, 1);
    if (g_ba.put) { g_ba.pick = k; lg("Coke Baggie: the next animation is %d, %s", k, BG_ACTIONS[k].name); }
}
static void bg_tries(void) {                       /* anim.txt */
    struct stat st;
    uint32_t now = 1;
    if (!stat("/data/leonida-ee/anim.txt", &st) && st.st_mtime != g_ba.file) {
        FILE *f = fopen("/data/leonida-ee/anim.txt", "r");
        g_ba.file = st.st_mtime; g_ba.n = g_ba.at = g_ba.wait = 0;
        for (int k; f && g_ba.n < 32 && fscanf(f, "%d", &k) == 1;) if (k >= 0 && k < (int)N_LINES(BG_ACTIONS)) g_ba.list[g_ba.n++] = k;
        if (f) fclose(f);
    }
    if (g_ba.at >= g_ba.n || (g_ba.wait && --g_ba.wait)) return;
    bg_pick(g_ba.list[g_ba.at]);
    if (!g_ba.put || phys_rw(BG_ACTION_AT(now), &now, 4, 1)) return;
    g_ba.at++; g_ba.wait = 12;
}
static void bg_actions(const struct bg_state *s, const struct bg_state *was) {
    if (s->started != was->started || s->refused != was->refused) g_ba.plays = g_ba.pick;
    const char *name = BG_ACTIONS[g_ba.plays].name;
    if (s->started != was->started) lg("Coke Baggie: animation %d started, %s", g_ba.plays, name);
    if (s->refused != was->refused) lg("Coke Baggie: animation %d, %s: the game says not now", g_ba.plays, name);
    if (s->not_now != was->not_now) lg("Coke Baggie: no animation, he has another item in his hand%s", s->stuck ? " or one did not end" : "");
    if (s->stops != was->stops) lg("Coke Baggie: animation %d told to end after %u ms", g_ba.plays, s->ran);
    if (!s->runs && (was->runs || s->started != was->started)) lg("Coke Baggie: animation %d %s after %u ms", g_ba.plays, s->stuck ? "DID NOT END" : "over", s->ran);
    if (!g_ba.put) bg_pick(0);
    else if (s->uses != was->uses) bg_pick((g_ba.pick + 1) % (int)N_LINES(BG_ACTIONS));   /* taken by the use: the one after it is next */
    if (!s->runs) bg_tries();
}
#endif
static void bg_not(const char *why) {
    g_bg.in = -1;
    lg("Coke Baggie: its code is not in: %s. A used baggie does nothing", why);
    check_value("Coke Baggie", CHECK_WRONG, "its code is not in: %s", why);
}
static void baggie_tick(void) {
    struct bg_state s;
    if (g_bg.pid != g_pid) {
        memset(&g_bg, 0, sizeof g_bg); g_bg.pid = g_pid;
#if BAGGIE_ACTION
        memset(&g_ba, 0, sizeof g_ba);
#endif
    }
    if (g_bg.in < 0) return;
    if (!g_own) {
        if (g_own_pending) check_value("Coke Baggie", CHECK_WAITS, "its memory block is not made yet");
        else bg_not("its memory block could not be made");
        return;
    }
    if (!g_bg.in) {
        int was = live_state(BG_LINES);
        if (!was) lg_step("Coke Baggie: writing its code now");
        if (was < 0 || (!was && live_write(BG_LINES, 1))) { bg_not(was < 0 ? "other code is in its place, another mod's or another Leonida build's" : "it could not be written"); return; }
        g_bg.in = 1;
        lg_step(was ? "Coke Baggie: its code is still in" : "Coke Baggie: its code is in");
        if (was) phys_rw(g_base + BG_S, &g_bg.s, sizeof g_bg.s, 0);   /* told by the Leonida before this one */
    }
    if (phys_rw(g_base + BG_S, &s, sizeof s, 0)) return;
    check_ran("Coke Baggie", s.frames);
    if (!s.frames) check_value("Coke Baggie", CHECK_WRONG, "its code is in and never ran");
    else {
        char n[96];
        bg_count(&s);
        int missed = g_bg.missed != g_bg.counted;
        if (missed) snprintf(n, sizeof n, "our code counted %d while the player owned %d", g_bg.counted, g_bg.missed);
        else if (g_bg.owned < 0) snprintf(n, sizeof n, "the number owned is not known now");
        else snprintf(n, sizeof n, "%d owned, %d counted", g_bg.owned, s.count);
        check_value("Coke Baggie", s.unread || missed ? CHECK_WRONG : CHECK_OK, "%s, %u used, %u effects given, %u by the game itself, %u without a wheel, %u unseen, %u taken back%s", n,
                    s.uses, s.given, s.by_game, s.gone, s.unseen, s.back, s.unread ? ", its records were missing or not as expected" : "");
    }
    bg_log(&s, &g_bg.s);
#if BAGGIE_ACTION
    bg_actions(&s, &g_bg.s);
#endif
    g_bg.s = s;
}
#endif
