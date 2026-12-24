/* Uncensored, the Coke Baggie: the shipped game side (baggie/baggie.c) in a small model of the game's two natives, its event and its item script, and the
   payload's side (baggie.h) on the same memory. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include "pline.h"
#include "baggie/baggie.c"
struct state S;
u8 *PLAYER;
u32 TIMER;
static int locked;
void lock(void *l) { assert(l == &locked && !locked); locked = 1; }
void unlock(void *l) { assert(l == &locked && locked); locked = 0; }

/* ---- the game. The animation of the pills reports a use once, Adrenaline's a second time at its end, the baggie's own never */
enum { PILLS = 0x995F2F8D, ADRENALINE = 0x515B8AA4, CIGARETTES = 0x3C9C3511 };
static u8 ped[8], other[8];
static int can, starts, bag, effects; static u32 item_seen, key_seen;
static u64 native(int start, const u32 *what) {                  /* {ped, ped, what} -> yes or no; they lock, read, answer, and the one that starts unlocks through us */
    u64 args[3] = { 1, 7, (u64)what }, ret[1] = { 99 };
    asked(&locked, &(struct call){ args, ret, 0 }); assert(locked && args[0] == 1 && args[1] == 7);
    const u32 *w = (const u32 *)args[2];
    if (w) { item_seen = w[0]; key_seen = w[3]; for (int i = 0; i < 24; i++) assert(i == 3 || w[i] == what[i]); }
    ret[0] = w && (start ? starts : can);
    if (start) started(&locked); else unlock(&locked);
    assert(!locked); return ret[0];
}
static int report(u8 *who, u32 phase, u32 item, u32 used) {      /* 1 = the script takes it for a use */
    struct { u64 prop; void *action; u32 item, x, used, y[4]; } info = { 9, 0, item, 7, used, { 7, 7, 7, 7 } }, was = info;
    event(who, phase, (u8 *)&info);
    int yes = info.used == 1; info.used = was.used; assert(!memcmp(&info, &was, sizeof info));
    if (yes && phase == 2 && who == ped && item == BAGGIE) effects++;
    return yes;
}
static int start(u32 item, u32 key) {                            /* the item script's "use item": it asks, starts, and takes the item after the yes */
    u32 what[24], before[24];
    for (u32 i = 0; i < 24; i++) what[i] = 0x1000 + i;
    what[0] = item; what[3] = key; memcpy(before, what, sizeof what);
    int yes = native(0, what) && native(1, what);
    assert(!memcmp(what, before, sizeof what));                  /* its own struct is as it was */
    if (yes && item == BAGGIE) bag--;
    return yes;
}
static int baggie(void) { return start(BAGGIE, 0x51A934CE); }

/* ---- the payload's side */
static char logged[4096], checked[256];
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static int g_own, g_own_pending, live, closing, close_at_write, write_fails, key_fails, unread, verdict; static pid_t g_pid; static uint64_t g_base = 0x119d8000;
static void lg(const char *f, ...) { size_t k = strlen(logged); va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k, f, a); va_end(a); }
#define lg_step(what) lg("%s", what)
static void check_value(const char *n, int ok, const char *f, ...) { va_list a; assert(!strcmp(n, "Coke Baggie")); verdict = ok; va_start(a, f); vsnprintf(checked, sizeof checked, f, a); va_end(a); }
static int own_gone(pid_t p) { return p != g_pid || closing; }
static int phys_rw(uint64_t a, void *b, size_t n, int wr) {
    assert(!closing && a == g_base + 0xE817000 && n <= sizeof S);
    if (wr) { assert(n == 4); if (key_fails) return -1; memcpy(&S, b, n); } else { if (unread) { memset(b, 0x77, n); return -1; } memcpy(b, &S, n); }
    return 0;
}
static int live_state(const struct pline *l, int n) { assert(n == 5 && l->rva == 0xE816000); return live; }
static int live_write(const struct pline *l, int n, int on) { assert(l && n == 5 && on && S.key && !live); if (close_at_write) { close_at_write = 0; closing = 1; return -1; } if (write_fails) return -1; live = 1; return 0; }   /* the key is there before the game can come to our code */
#define N_LINES(l) (int)(sizeof l / sizeof l[0])
#include "baggie.h"
_Static_assert(offsetof(struct state, held) == offsetof(struct bg_state, held) && offsetof(struct state, started) == offsetof(struct bg_state, started) &&
               offsetof(struct state, what) == offsetof(struct bg_state, what) && offsetof(struct state, reported) == offsetof(struct bg_state, reported), "the same");
static int said(const char *s) { logged[0] = 0; baggie_tick(); return s ? strstr(logged, s) != NULL : !logged[0]; }
static void game(void) {
    memset(&S, 0, sizeof S); PLAYER = ped; TIMER = 500000; can = starts = 1; bag = 5; effects = 0;
    g_pid++; g_own = 1; live = closing = write_fails = key_fails = unread = 0; assert(said("its code is in") && live && S.key == BG_KEY && verdict == CHECK_OK);
}

int main(void) {
    static const u32 KEYS[] = { PILLS, ADRENALINE };
    assert(BG_KEY == PILLS || BG_KEY == ADRENALINE);
    for (int k = 0; k < 2; k++) {
        /* a baggie: the game gets it with the other item's key, and its report goes to the script. A second one does not */
        game(); S.key = KEYS[k]; assert(baggie() && item_seen == BAGGIE && key_seen == KEYS[k] && bag == 4 && !effects);
        assert(said("Coke Baggie: 1 used, the game reported 0 to its script, 0 second")); TIMER += 700; assert(report(ped, 2, BAGGIE, 1) && effects == 1);
        assert(said("0 second")); TIMER += 2000; assert(!report(ped, 2, BAGGIE, 1) && !report(ped, 2, BAGGIE, 1) && effects == 1);
        assert(said("1 used, the game reported 1 to its script, 2 second reports") && !strcmp(checked, "1 used, 1 reported, 2 second reports kept back, the game asked if he may: yes") && said(NULL));
        /* the next one, soon after */
        TIMER += 500; assert(baggie() && report(ped, 2, BAGGIE, 1) && !report(ped, 2, BAGGIE, 1) && effects == 2 && S.held == 3 && S.started == 2 && S.reported == 2);
        /* two quickly after each other, reported in any order: each gets its effect, and never more than one */
        game(); S.key = KEYS[k]; baggie(); TIMER += 300; baggie(); assert(report(ped, 2, BAGGIE, 1) && report(ped, 2, BAGGIE, 1) && !report(ped, 2, BAGGIE, 1) && effects == 2 && bag == 3);
        game(); baggie(); TIMER += 700; report(ped, 2, BAGGIE, 1); baggie(); assert(report(ped, 2, BAGGIE, 1) && !report(ped, 2, BAGGIE, 1) && !report(ped, 2, BAGGIE, 1) && effects == 2);
        game(); baggie(); baggie(); baggie(); for (int i = 0; i < 6; i++) report(ped, 2, BAGGIE, 1); assert(effects == 3 && S.held == 3);
    }
    /* he cannot do it now: nothing starts, the baggie stays, and no report is owed for it */
    game(); can = 0; assert(said(NULL) && strstr(checked, "may: no") && !baggie() && bag == 5 && !S.started && !S.open && said(NULL) && strstr(checked, "0 used, 0 reported, 0 second reports kept back, the game asked if he may: yes")); can = 1; starts = 0; assert(!baggie() && bag == 5 && !S.started && !S.open);
    starts = 1; assert(baggie() && report(ped, 2, BAGGIE, 1) && !report(ped, 2, BAGGIE, 1) && effects == 1);
    starts = 0; assert(!baggie() && !report(ped, 2, BAGGIE, 1) && effects == 1);   /* a no after a yes changes nothing */
    /* a baggie that was never reported counts for a minute; after that a report without a start is the game's own business */
    game(); baggie(); TIMER += 59999; baggie(); assert(S.open == 2); TIMER += 60000; baggie(); assert(S.open == 1 && S.at == TIMER);
    report(ped, 2, BAGGIE, 1); TIMER += 59999; assert(!report(ped, 2, BAGGIE, 1)); TIMER++; assert(report(ped, 2, BAGGIE, 1) && !S.open && S.reported == 2);
    game(); assert(report(ped, 2, BAGGIE, 1) && !S.open); baggie(); TIMER = 100; assert(report(ped, 2, BAGGIE, 1) && !S.open); baggie(); assert(S.open == 1);   /* also when the clock starts again */
    /* other items, another key, no item, no arguments: not ours, and what is open stays open */
    game(); assert(start(CIGARETTES, OWN_KEY) && key_seen == OWN_KEY && start(CIGARETTES, PILLS) && key_seen == PILLS && start(BAGGIE, ADRENALINE) && key_seen == ADRENALINE && !S.started && !S.answer && !S.what[0]);
    assert(!native(0, 0) && !native(1, 0)); { u64 ret[1]; struct call c = { 0, ret, 0 }; asked(&locked, &c); started(&locked); } assert(!S.started);
    baggie(); start(CIGARETTES, PILLS); assert(S.started == 1 && S.open == 1);
    /* other reports: another ped, another item, another kind of event, not a use */
    assert(report(other, 2, BAGGIE, 1) && report(ped, 2, CIGARETTES, 1) && report(ped, 1, BAGGIE, 1) && report(ped, 3, BAGGIE, 1) && !report(ped, 2, BAGGIE, 0) && S.open == 1 && !S.reported);
    assert(report(ped, 2, BAGGIE, 1) && !S.open && report(other, 2, BAGGIE, 1) && report(ped, 2, CIGARETTES, 1) && report(ped, 2, CIGARETTES, 1) && report(ped, 1, BAGGIE, 1) && report(ped, 3, BAGGIE, 1) && !S.held);

    /* the payload: the Leonida after this one finds the code, puts its key in and tells nothing twice */
    game(); baggie(); baggie_tick(); S.key = 5; memset(&g_bg, 0, sizeof g_bg); assert(said("its code is still in") && !strstr(logged, "used") && S.key == BG_KEY && said(NULL)); report(ped, 2, BAGGIE, 1); assert(said("reported 1"));
    /* a new game */
    game(); assert(!strstr(logged, "used") && !strcmp(checked, "0 used, 0 reported, 0 second reports kept back, the game asked if he may: no"));
    /* what can go wrong: told once, and then left alone until the next game */
    static const struct { int live, key, write; const char *why; } BAD[] = { { -1, 0, 0, "another Leonida build's code is in this game" }, { 0, 1, 0, "could not be written" }, { 0, 0, 1, "could not be written" }, { 1, 1, 0, "could not be written" } };
    for (int i = 0; i < 4; i++) {
        g_pid++; memset(&S, 0, sizeof S); live = BAD[i].live; key_fails = BAD[i].key; write_fails = BAD[i].write;
        assert(said(BAD[i].why) && !strstr(logged, "does nothing") == !i && verdict == CHECK_WRONG && g_bg.in == -1); live = key_fails = write_fails = 0; assert(said(NULL) && !live && (i == 2 || !S.key));
    }
    for (int i = 0; i < 4; i++) { g_pid++; live = i == 2 ? -1 : 0; g_own = i != 3; g_own_pending = 0; closing = i != 1; close_at_write = i == 1; verdict = 9; logged[0] = 0; baggie_tick(); assert(closing && !strstr(logged, "not in") && verdict == 9 && !live != (i == 2)); closing = 0; }   /* the game closes: no fault, nothing told */
    g_own = 1; live = 0; g_pid++; g_own = 0; g_own_pending = 1; assert(said(NULL) && verdict == CHECK_WAITS); g_own = 1; assert(said("its code is in"));
    g_pid++; live = g_own = g_own_pending = 0; assert(said("block could not be made") && said(NULL) && !live);
    game(); baggie(); unread = 1; assert(said(NULL)); unread = 0; assert(said("1 used"));
    puts("baggie: ok"); return 0;
}
