/* The Coke Baggie workaround of Uncensored (test_baggie_anim.c: the build with the animation): the shipped game side (baggie/baggie.c) in a small model of the game, and what the
   payload (baggie.h) reads from it and says. One frame() is one frame of play. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include "pline.h"
static unsigned long long cpu;
#ifndef BAGGIE_ACTION
#define BAGGIE_ACTION 0
#endif
#define CLOCK cpu
#include "baggie/baggie.c"
struct state S;
u8 *PLAYER, *DATABASE, BAR_ON;
u32 TIMER, UI_FLAGS;

enum { JASON, LUCIA, NEW_JASON, PEDS };
static struct { _Alignas(16) u8 ped[0x100]; u8 factor[0x40], stamina[0x80], part[0x30], block[0x70], health[0x60], holder[0x20], inventory[0x80], bag[0x18], stack[3][0x48];
    u8 *stacks[3]; } P[PEDS];
static u8 items[3 * 0x68];
#define BAGGIES(i) AT(P[i].stack[1], 0x18, i64)                 /* between a stack of cigarettes and a baggie in another slot */
static const u32 ID[PEDS] = { 0x60001, 0x60002, 0x460001 };
static int locked, healths, bars, task;
static int who(u32 ped) { for (int i = 0; i < PEDS; i++) if (ID[i] == ped) return i; assert(!"a ped of the game"); return -1; }
void lock(void *l) { (void)l; assert(!locked); locked = 1; }
void unlock(void *l) { (void)l; assert(locked); locked = 0; }
u8 *factor_of(u32 p) { return P[who(p)].factor; }
u8 *stamina_of(u32 p) { return P[who(p)].stamina; }
u8 *health_of(u32 p) { return P[who(p)].part; }
u8 *bag_of(u32 p) { return P[who(p)].holder; }
#define FACTOR(i) AT(P[i].factor, 0x38, float)
#define STAMINA(i) AT(P[i].stamina, 0x68, float)
#define HP(i) AT(P[i].health, 0x50, float)
void stamina_add(float points, u8 *st, u32 told) {              /* the game's function with our jump in it */
    assert(!told);
    float now = AT(st, 0x68, float) + drain(points, st), full = AT(st, 0x60, float);
    AT(st, 0x68, float) = now < 0 ? 0 : now > full ? full : now;
}
static int blind;                                               /* the count sees nothing, as in test build 5 */
i64 item_count(u8 *inventory, u32 item, u32 group) {             /* the game's own function runs in own/emu.py */
    assert(item == 0x86C4F67D && locked);
    for (int i = 0; i < PEDS; i++) if (inventory == P[i].inventory) return group != 0x4EDDCF4E || blind ? 0 : BAGGIES(i);
    assert(!"an inventory"); return 0;
}
void handle_of(u8 *ped, u64 h[2], u32 kind) { assert(kind == 2 && ped == PLAYER); h[0] = AT(ped, 0x9C, u32); h[1] = 7; }
u8 *entity_of(const u64 h[2]) { assert(locked && h[0]); return h[1] == 7 ? P[who((u32)h[0])].ped : P[LUCIA].ped; }
static void health_native(struct call *c) {                     /* the game's, with our call in it: less than 0 does nothing, never more than full */
    health_set(0, c); assert(locked);
    int i = who((u32)c->args[0]); float to = (float)(i32)c->args[2];
    if (to >= 0) HP(i) = to > AT(P[i].health, 0x48, float) ? AT(P[i].health, 0x48, float) : to;
    unlock(0);
}
static void script(int i, int points) { u64 a[7] = { ID[i], 7, (u64)(i64)points }; health_native(&(struct call){ a, 0, 0 }); }
static int cut;                                                 /* the script keeps so many points */
static void takes(int n) { for (; n--;) { int to = (int)HP(JASON) - (int)(AT(P[JASON].health, 0x48, float) / 4); script(JASON, cut && to < cut ? cut : to); } }
void set_health(struct call *c) {
    lock(0); healths++;
    assert(S.g.asking && !(c->flags >> 31) && c->args[1] == 7 && c->args[2] >= 50 && !c->args[3] && !c->args[4] && !c->args[5] && !c->args[6]);
    unlock(0); health_native(c);
}
void show_bar(struct call *c) { lock(0); bars++; assert(c->args[0] == 1 && c->args[1] != BAR_ON); BAR_ON = (u8)c->args[1]; unlock(0); }

#if BAGGIE_ACTION
static int answer, able, foot, asks, asked_first, stops, stops_it; static u32 asked[32];
void *held_item(u32 ped, u32 slot) { who(ped); assert(!slot && locked); return task ? &task : 0; }
void on_foot(struct call *c) { assert(!locked && c->args[1] == 7); c->ret[0] = (u64)foot; }
void can_start(struct call *c) { assert(!locked && c->args[1] == 7); asked_first++; c->ret[0] = (u64)able; }
void stop_action(struct call *c) { assert(!locked && c->args[1] == 7 && !c->args[2] && !c->args[3] && !c->args[4]); stops++; if (stops_it) task = 0; }
void start_action(struct call *c) {                             /* the game's native with our call in it */
    assert(!locked && c->args[1] == 7 && asked_first == asks + 1); asks++; memcpy(asked, (void *)c->args[2], sizeof asked);
    if (answer) { task = 1; c->ret[0] = 1; } else c->ret[0] = 0;
}
#endif

/* the records as read on the console (items.txt of 2026-12-23), between two other items */
static u32 tags[4][2] = { { 0x278bd33c, 0x42d03bde }, { 0x51a934ce, 0xc76bc07d }, { 0x9a28520f, 0x42d03bde }, { 0xf7956f22, 0x42d03bde } };
static u8 database[0x70];
static u32 effects[6][7], ids[5] = { 0x4ea13e37, 0xb70b95e3, 0x211952e8, 0x72359f6e, 0x7f11f05f };
static void record(int i, u32 id, u32 type, float value, u32 units) {
    memset(effects[i], 0, sizeof effects[i]);
    effects[i][0] = id; effects[i][1] = type; effects[i][2] = (u32)(i32)value; memcpy(&effects[i][3], &value, 4); effects[i][4] = units;
}
static void data(void) {
    DATABASE = database;
    AT(database, 0x58, void *) = items; AT(database, 0x60, u16) = 3;
    AT(database, 0x30, void *) = effects; AT(database, 0x38, u16) = 6;
    AT(items, 0, u32) = AT(items, 8 + 8, u32) = 0x0A7DF80E; AT(items + 0x68, 0, u32) = AT(items + 0x68, 8 + 8, u32) = 0x86C4F67D; AT(items + 0xD0, 0, u32) = 0xD0000000;
    AT(items + 0x68, 0x58, void *) = ids; AT(items + 0x68, 0x60, u16) = 5; AT(items + 0x68, 0x38, void *) = tags; AT(items + 0x68, 0x40, u16) = 4;
    record(0, 0x211952e8, 0x283bf6dd, -25, 0); record(1, 0x4ea13e37, 0x657862a6, 100, 0); record(2, 0x72359f6e, 0x9440db87, 0, 30);
    record(3, 0x7f11f05f, 0x6791aa85, 50, 30); record(4, 0xb70b95e3, 0x4def589f, 0, 30); record(5, 0xffffffff, 0x6791aa85, 90, 99);
}
static void look_at_all(void);
static void frames(int n, int ms) {
    for (; n--; TIMER += (u32)ms) { cpu += 26000000; tick(0); assert(locked); unlock(0); tick(0); unlock(0); }   /* many calls in a frame */
}
static void seconds(int s) { frames(s * 50, 20); }
static void sprint(int s) { for (; s--;) for (int i = 0; i < 50; i++) { stamina_add(-0.06f * FACTOR(who(S.ped)), P[who(S.ped)].stamina, 0); frames(1, 20); } }
static void game(void) {                                        /* a new game, Jason with 3 baggies and half his stamina */
    memset(&S, 0, sizeof S); memset(P, 0, sizeof P);
    for (int i = 0; i < PEDS; i++) {
        AT(P[i].ped, 0x9C, u32) = ID[i]; FACTOR(i) = 1; AT(P[i].stamina, 8, u64) = (u64)P[i].ped | 5;
        AT(P[i].stamina, 0x60, float) = 48; STAMINA(i) = 20;
        AT(P[i].part, 0x20, u8 *) = P[i].block; AT(P[i].block, 0x68, u8 *) = P[i].health; AT(P[i].holder, 0x18, u8 *) = P[i].inventory;
        AT(P[i].inventory, 0x78, void *) = P[i].bag; AT(P[i].bag, 8, void *) = P[i].stacks; AT(P[i].bag, 0x10, u16) = 3;
        for (int k = 0; k < 3; k++) { P[i].stacks[k] = P[i].stack[k]; AT(P[i].stack[k], 0x18, i64) = 40; AT(P[i].stack[k], 0x38, u8 *) = items + 8 + (k ? 0x68 : 0); AT(P[i].stack[k], 0x40, u32) = k < 2 ? 0xDFB35A06 : 0xD140C7B7; }
        AT(P[i].health, 0x44, float) = 70; AT(P[i].health, 0x48, float) = HP(i) = 100 + 30; BAGGIES(i) = 3;
    }
    data(); PLAYER = P[JASON].ped; UI_FLAGS = 0; BAR_ON = 0; TIMER = 5000; healths = bars = locked = task = blind = cut = 0;
    look_at_all(); seconds(2);
}
static void wheel_use(int i) { UI_FLAGS = 4; frames(20, 5); BAGGIES(i)--; frames(2, 5); UI_FLAGS = 0; frames(4, 20); }
static void used(void) { wheel_use(JASON); seconds(1); frames(5, 20); }   /* and the second it waits; the animation, refused here, is asked for after 0.3 s */
/* a use at which the game's script lets n baggies go: takes their prices and lowers the factor. order: the count, the prices and the factor one after the other,
   gap frames between them; as measured on 2026-12-23 but for the order, which is not known */
static void game_use(int n, int order, int gap) {
    static const char *const O[] = { "cpf", "cfp", "pcf", "pfc", "fcp", "fpc" };
    UI_FLAGS = 4; frames(20, 5);
    for (const char *o = O[order]; *o; o++) {
        if (*o == 'c') BAGGIES(JASON)--;
        if (*o == 'p') for (int i = 0; i < n; i++) { if (i) frames(gap, 5); takes(1); }
        if (*o == 'f') { FACTOR(JASON) = 0.5f; BAR_ON = 1; }
        frames(gap, 5);
    }
    frames(2, 5); UI_FLAGS = 0; frames(4, 20);
}
static float sprint_loss(int s) { float a = STAMINA(who(S.ped)); sprint(s); return a - STAMINA(who(S.ped)); }
static int near(float a, float b) { return a - b < 0.02f && b - a < 0.02f; }

/* ---- the payload's side: it reads S as the game's memory */
static char logged[16384], checked[256];
static int g_own = 1, g_own_pending, state_now, writes, write_fails; static pid_t g_pid = 5; static uint64_t g_base = 0x400000;
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { size_t k = strlen(logged); va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k, f, a); va_end(a); }
static void lg_step(const char *w) { lg("%s", w); }
static void check_value(const char *n, int ok, const char *f, ...) { va_list a; va_start(a, f); int k = sprintf(checked, "%s %d ", n, ok); vsnprintf(checked + k, sizeof checked - (size_t)k, f, a); va_end(a); }
static void check_ran(const char *n, uint32_t c) { (void)n; (void)c; }
static uint64_t unreadable, g_cr3 = 7; static int reads, reads_left = 1 << 30;                      /* the game goes after so many reads */
static uint64_t proc_cr3(pid_t pid) { assert(pid == g_pid); return reads < reads_left ? g_cr3 : 0; }
static int phys_rw(uint64_t a, void *b, size_t n, int wr) {
    u64 off = a - g_base - 0xE817000;
    assert(!wr || (BAGGIE_ACTION && off >= 0x104 && off + n <= sizeof S));       /* it only chooses the animation */
    if (wr) { memcpy((u8 *)&S + off, b, n); return 0; }
    if (!off) { assert(n == sizeof S); memcpy(b, &S, n); return 0; }
    assert(reads++ < reads_left + 20);
    if (a == unreadable) return -1;
    memcpy(b, (void *)a, n); return 0;
}
static int live_state(const struct pline *l, int n);
static int live_write(const struct pline *l, int n, int on);
#define N_LINES(l) (int)(sizeof l / sizeof l[0])
#include "baggie.h"
static int live_state(const struct pline *l, int n) { (void)n; (void)l; return state_now; }
static int live_write(const struct pline *l, int n, int on) { assert(l[n - 1].n == 5 && !l->orig[l->n * 2] && l->orig[0] == '0' && n > 3 && on && strstr(logged, "writing its code now")); writes++; if (write_fails) return -1; state_now = 1; return 0; }
static void look_at_all(void) { logged[0] = 0; g_pid++; state_now = 0; baggie_tick(); assert(state_now == 1); seconds(1); baggie_tick(); assert(strstr(logged, "the player owns 3, our code counts 3")); }
static int said(const char *s) { logged[0] = 0; baggie_tick(); return strstr(logged, s) != NULL; }
static int silent(void) { return !said("Coke") && !logged[0]; }

int main(void) {
    /* no item: the game as it is */
    game(); assert(S.frames == 150 && silent() && near(sprint_loss(4), 12.0f) && !S.e.given);
    /* a use: a second later full, half the loss, a quarter of the full health, the look; after 30 s all of it over */
    game(); used();
    assert(S.n.uses == 1 && S.e.given == 1 && near(STAMINA(JASON), 48) && HP(JASON) == 97 && healths == 1 && BAR_ON && bars == 1);
    assert(FACTOR(JASON) == 1.0f && near(sprint_loss(6), 9.0f));
    assert(said("use 1 noticed, 2 left; the game's drain factor before it 1.000") && strstr(logged, "stamina 20.0 to 48.0 of 48.0, drain factor 0.500 instead of 1.000, health 130 to 97"));
    seconds(22); assert(S.e.until && BAR_ON);
    seconds(3); assert(!S.e.until && !BAR_ON && bars == 2 && S.e.why == TIME_UP);
    assert(said("the time is up") && strstr(logged, "lost 9.0 where the game took 18.0, drain factor in it 0.500; now the game's 1.000"));
    STAMINA(JASON) = 48; assert(near(sprint_loss(4), 12.0f) && silent() && strstr(checked, "Coke Baggie 1 2 owned, 2 counted, 1 used, 1 effects given"));
    used(); sprint(1); assert(near(S.e.wanted, 3) && near(S.e.lost, 1.5f));
    game(); used(); BAR_ON = 0; seconds(1); assert(BAR_ON && bars == 2); TIMER += 29000; BAR_ON = 0; seconds(1); assert(!S.e.until && !BAR_ON && bars == 2);
    /* a refill is never made smaller, and other peds lose what they always lost */
    game(); used(); STAMINA(JASON) = 5; stamina_add(10, P[JASON].stamina, 0); assert(near(STAMINA(JASON), 15));
    stamina_add(-3, P[LUCIA].stamina, 0); assert(near(STAMINA(LUCIA), 17));
    /* the last points go as in the game, which takes what is left at most: the bar gets to 0 */
    game(); used(); STAMINA(JASON) = 1; for (int i = 0; i < 40; i++) { float left = STAMINA(JASON), rate = 0.06f; stamina_add(rate < left ? -rate : -left, P[JASON].stamina, 0); frames(1, 20); } assert(STAMINA(JASON) == 0);
    /* a second use while it runs: 30 s from then on; and one at the very end */
    game(); used(); sprint(2); seconds(18); used(); assert(near(S.e.wanted, 6) && S.e.given == 2 && HP(JASON) == 64 && bars == 1); seconds(20); assert(S.e.until); seconds(12); assert(!S.e.until && S.e.ended == 1);
    game(); used(); wheel_use(JASON); seconds(2); assert(S.e.given == 2);
    /* health: never below 50, and never up */
    game(); HP(JASON) = 60; used(); assert(HP(JASON) == 50); game(); HP(JASON) = 30; used(); assert(HP(JASON) == 30 && !healths && S.e.given == 1);
    /* not a use: a sale, a drop or a mission without the wheel; a skim; several at once; one sold just before the wheel opens */
    game(); BAGGIES(JASON)--; seconds(3); assert(!S.n.uses && S.n.gone == 1 && !S.e.given && said("without a wheel"));
    game(); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON)++; frames(20, 5); UI_FLAGS = 0; seconds(3); assert(!S.n.uses && !S.n.gone && S.n.count == 4);
    game(); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON) = 0; frames(20, 5); assert(!S.n.uses && S.n.gone == 1);
    game(); while (S.frames % LOOK_IDLE) frames(1, 20);
    BAGGIES(JASON)--; UI_FLAGS = 4; seconds(1); assert(!S.n.uses);
    /* the wheel was closed long before */
    game(); UI_FLAGS = 4; frames(20, 5); UI_FLAGS = 0; seconds(2); BAGGIES(JASON)--; seconds(2); assert(!S.n.uses && S.n.gone == 1);
    /* the last one; one skimmed and used in the same wheel; the use seen after the wheel is closed */
    game(); BAGGIES(JASON) = 1; seconds(1); used(); assert(S.e.given == 1 && !S.n.count);
    game(); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON)++; frames(8, 5); BAGGIES(JASON)--; frames(8, 5); assert(S.n.uses == 1);
    game(); UI_FLAGS = 4; frames(20, 5); UI_FLAGS = 0; frames(5, 20); BAGGIES(JASON)--; seconds(2); assert(S.e.given == 1);
    /* a pause: the time stands still; what changes in it is no use */
    game(); used(); u32 left = S.e.until - TIMER; UI_FLAGS = 0x10C; frames(500, 0); frames(1, 1); BAGGIES(JASON) = 2 - 1; frames(5, 0); UI_FLAGS = 0; cpu += 60 * BREAK_TICKS; frames(1, 1);
    assert(S.e.until - TIMER >= left - 2 && S.n.uses == 1); seconds(2); assert(S.n.uses == 1 && !S.n.gone);
    game(); UI_FLAGS = 4; frames(20, 5); UI_FLAGS = 0x10C; BAGGIES(JASON)--; frames(20, 5); UI_FLAGS = 4; frames(20, 5); assert(!S.n.uses && !S.n.gone);
    /* slow motion: 30 s of game time */
    game(); used(); frames(3000, 5); assert(S.e.until); frames(3100, 5); assert(!S.e.until);
    /* a load with the wheel just closed: the same ped and fewer baggies after a break of the clock */
    game(); UI_FLAGS = 4; frames(20, 5); UI_FLAGS = 0; frames(2, 20); cpu += 5 * BREAK_TICKS; BAGGIES(JASON)--; seconds(2); assert(!S.n.uses && !S.n.gone);
    /* a load or a respawn while it runs or waits: a new ped, nothing of it left; the clock may go back */
    game(); used(); PLAYER = 0; frames(50, 20); assert(!S.e.until && S.e.why == OTHER_PED); PLAYER = P[NEW_JASON].ped; TIMER = 100; seconds(1);
    assert(!BAR_ON && !S.e.until && near(sprint_loss(2), 6)); assert(said("another character, a respawn or a loaded save"));
    game(); wheel_use(JASON); PLAYER = P[NEW_JASON].ped; seconds(3); assert(S.n.uses == 1 && !S.e.given && HP(NEW_JASON) == 130);
    game(); used(); TIMER = 100; assert(near(drain(-1, P[JASON].stamina), -1)); frames(2, 20); assert(!S.e.until);
    /* the other character has another number of baggies, and none of the effect */
    game(); used(); BAGGIES(LUCIA) = 1; PLAYER = P[LUCIA].ped; frames(3, 20); assert(!S.e.until && !BAR_ON && S.n.uses == 1);
    STAMINA(LUCIA) = 48; assert(near(sprint_loss(4), 12.0f)); PLAYER = P[JASON].ped; seconds(2); assert(!S.e.until && S.n.uses == 1);
    /* death while it runs, and while it waits */
    game(); used(); HP(JASON) = 0; frames(3, 20); assert(!S.e.until && S.e.why == DIED && !BAR_ON);
    game(); wheel_use(JASON); HP(JASON) = 0; seconds(2); assert(!S.e.given && !healths);
    /* Adrenaline first: its factor is not added to, its look stays when ours ends, ours stays when its ends */
    game(); FACTOR(JASON) = 0.5f; BAR_ON = 1; seconds(3); used(); assert(S.e.given == 1 && !bars && near(sprint_loss(4), 6.0f));
    FACTOR(JASON) = 1; BAR_ON = 0; frames(2, 20); assert(S.e.until && BAR_ON && near(sprint_loss(4), 6.0f)); seconds(24); assert(!S.e.until && !BAR_ON);
    game(); FACTOR(JASON) = 0.5f; BAR_ON = 1; seconds(3); used(); seconds(32); assert(!S.e.until && BAR_ON && !bars);
    game(); FACTOR(JASON) = 0.8f; seconds(3); used(); assert(near(sprint_loss(4), 6.0f));   /* 4 s x 3 points x 0.5 */
    /* the game gives the effect itself, at once or later, or an Adrenaline is taken while ours runs: ours stays out */
    game(); wheel_use(JASON); FACTOR(JASON) = 0.5f; BAR_ON = 1; seconds(3); assert(S.e.by_game == 1 && !S.e.given && !healths && !bars && HP(JASON) == 130);
    assert(said("the game gave its own effect, drain factor 1.000 to 0.500") && silent());
    game(); used(); FACTOR(JASON) = 0.6f; seconds(1); assert(!S.e.until && S.e.why == BY_GAME && S.e.by_game == 1 && BAR_ON && bars == 1 && near(sprint_loss(4), 7.2f));
    /* a quick second use, where the game gives its own effect for both and takes both prices (32 of 32.5): in the end he has paid two, whoever took
       them, in every order; no refill and no 30 s of ours on top, and he never stands lower than the game alone would leave him */
    for (int order = 0; order < 6; order++) for (int gap = 0; gap < 3; gap++) {
        game(); used(); seconds(10); STAMINA(JASON) = 11; said(""); assert(HP(JASON) == 97 && S.g.owing == 1);
        game_use(2, order, gap); assert(HP(JASON) == 66 && S.e.why == BY_GAME && S.e.by_game == 1 && !S.g.owing && !S.e.until && !S.e.waits);
        assert(said("use 2 noticed, 1 left; the game's drain factor before it 1.000") && strstr(logged, "the price of 2 itself, health 97 to 66; 33 of that is ours given back"));
        assert(strstr(logged, "the game gave its own effect, drain factor 1.000 to 0.500") && strstr(logged, "the game gives one itself") && !strstr(logged, "effect 2"));
        seconds(29); assert(S.e.given == 1 && healths == 1 && HP(JASON) == 66 && STAMINA(JASON) == 11 && !S.e.until && BAR_ON && silent());
        FACTOR(JASON) = 1; BAR_ON = 0; seconds(2); assert(bars == 1 && S.e.by_game == 1 && !S.e.until && silent());
    }
    /* one call for both prices */
    game(); used(); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON)--; script(JASON, 97 - 64); FACTOR(JASON) = 0.5f; frames(4, 5); assert(HP(JASON) == 66 && S.e.by_game == 1);
    /* the game gives it for the second one alone, as if it had forgotten the first: one price each, nothing given back */
    for (int order = 0; order < 6; order++) if (order != 2 && order != 3 && order != 5) {
        game(); used(); seconds(10); game_use(1, order, 1); assert(HP(JASON) == 65 && S.g.back == 0 && S.e.by_game == 1); seconds(3); assert(S.e.given == 1); }
    /* a third use while the game's own runs: the game takes it, or holds it back again and ours gives it; one price each time */
    game(); used(); seconds(10); game_use(2, 0, 0); seconds(10); HP(JASON) = 120; game_use(1, 0, 0); seconds(3); assert(HP(JASON) == 88 && S.e.given == 1 && S.e.by_game == 2 && !S.g.owing);
    game(); used(); seconds(10); game_use(2, 0, 0); seconds(10); HP(JASON) = 120; used(); assert(HP(JASON) == 87 && S.e.given == 2 && S.e.until && S.g.owing == 1);
    seconds(15); FACTOR(JASON) = 1; BAR_ON = 0; frames(2, 20); assert(S.e.until && BAR_ON); STAMINA(JASON) = 48; assert(near(sprint_loss(4), 6.0f)); seconds(15); assert(!S.e.until && !BAR_ON);   /* the game's ends first */
    BAGGIES(JASON) = 4; seconds(1); HP(JASON) = 97; game_use(3, 0, 0); assert(HP(JASON) == 130 - 96 && !S.g.owing);   /* held back twice, now three prices, one of them ours */
    /* five held back, the last two paid with 50 and nothing for want of health; then the game takes six */
    game(); BAGGIES(JASON) = 9; AT(P[JASON].health, 0x48, float) = HP(JASON) = 400; seconds(1);
    for (int i = 0; i < 5; i++) { used(); assert(HP(JASON) == (i < 3 ? 300 - 100 * i : 50) && S.g.owing == i + 1u); }
    HP(JASON) = 49; game_use(6, 0, 0); assert(S.g.back == 350 && HP(JASON) == 99 && !S.g.owing && S.g.given_back == 5);
    /* little health. 60: ours took 10. The game alone would leave 28 and then do nothing, as 28 - 32 is less than 0; or its script keeps 1 point */
    game(); HP(JASON) = 60; used(); assert(HP(JASON) == 50); game_use(2, 0, 0); assert(HP(JASON) == 28);
    game(); HP(JASON) = 60; used(); cut = 1; game_use(2, 0, 0); assert(HP(JASON) == 1);
    game(); HP(JASON) = 90; used(); assert(HP(JASON) == 57); game_use(2, 0, 0); assert(HP(JASON) == 25);                                /* alone: 90, 58, 26 */
    game(); HP(JASON) = 84; used(); assert(HP(JASON) == 51); HP(JASON) = 40; cut = 1; game_use(2, 0, 0); assert(HP(JASON) == 8);         /* 11 lost elsewhere: 73, 41, 9 */
    game(); HP(JASON) = 40; used(); assert(HP(JASON) == 40); game_use(2, 0, 0); assert(HP(JASON) == 8 && S.g.back == 0 && S.g.left == 8);                  /* ours took nothing */
    /* healed in between: our price is not given back above the full points */
    game(); used(); HP(JASON) = 120; game_use(2, 0, 0); assert(HP(JASON) == 130 - 64); 
    /* Adrenaline in between: its effect takes over; our price stays paid, unless it lets the baggie go too */
    game(); used(); seconds(5); UI_FLAGS = 4; frames(20, 5); FACTOR(JASON) = 0.5f; BAR_ON = 1; script(JASON, 130); UI_FLAGS = 0; seconds(2);
    assert(HP(JASON) == 130 && !S.g.took_at && S.e.by_game == 1 && S.e.why == BY_GAME && S.g.owing == 1); HP(JASON) = 97; used(); assert(HP(JASON) == 64 && S.e.given == 2);
    game(); used(); seconds(5); UI_FLAGS = 4; frames(20, 5); takes(1); FACTOR(JASON) = 0.5f; frames(3, 5); assert(HP(JASON) == 98 && !S.g.owing && S.e.by_game == 1);
    /* what is no price: a cigarette's draws, a heal, a lot or a little lost by a script, another ped, long after the use */
    game(); used(); UI_FLAGS = 4; frames(3, 5); for (int i = 0; i < 9; i++) script(JASON, (int)HP(JASON) - 4); script(JASON, 100); script(JASON, 50); script(JASON, 40); assert(HP(JASON) == 40 && !S.g.took_at && S.e.until);
    game(); used(); UI_FLAGS = 4; frames(3, 5); for (int less = 1; less < 60; less++) if (less < 31 || less > 34) { HP(JASON) = 98; script(JASON, 98 - less); assert(HP(JASON) == 98 - less && !S.g.took_at && S.g.owing == 1); }   /* a price is 32.5 */
    game(); used(); HP(LUCIA) = 130; { u64 a[7] = { ID[LUCIA], 9, 65 }; health_native(&(struct call){ a, 0, 0 }); } assert(HP(LUCIA) == 65 && HP(JASON) == 97 && !S.g.took_at);
    { u64 a[7] = { 0, 0, 65 }; health_set(0, &(struct call){ a, 0, 0 }); unlock(0); } assert(!S.g.took_at);
    game(); used(); seconds(3); HP(JASON) = 5; script(JASON, 1); assert(HP(JASON) == 1 && !S.g.took_at);
    game(); record(0, 0x211952e8, 0x283bf6dd, 0, 0); used(); script(JASON, 90); assert(HP(JASON) == 90 && !S.g.took_at);
    /* the script lets one go later, without a new use; its two prices far apart; both late, after ours for the second */
    game(); used(); seconds(5); takes(1); assert(HP(JASON) == 98 && !S.g.owing && S.e.until && !S.e.by_game);
    game(); used(); seconds(5); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON)--; takes(1); UI_FLAGS = 0; assert(HP(JASON) == 65); frames(79, 20); takes(1); assert(HP(JASON) == 66 && S.e.by_game == 1);
    game(); used(); seconds(5); used(); assert(HP(JASON) == 64); takes(2); assert(HP(JASON) == 66 && !S.g.owing);
    game(); used(); game_use(1, 0, 0); assert(S.g.owing == 1); seconds(4); UI_FLAGS = 4; frames(20, 5); takes(1); assert(HP(JASON) == 66 && !S.g.owing);
    /* its price alone, the factor does not move; a game that gives it every time, its signs before the count falls; a ped that comes with a boost */
    game(); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON)--; takes(1); frames(5, 5); assert(said("drain factor 1.000 to 1.000") && S.e.by_game == 1); seconds(3); assert(!S.e.given);
    game(); game_use(1, 4, 0); assert(S.e.by_game == 1); FACTOR(JASON) = 1; seconds(5); used(); game_use(2, 4, 0); assert(S.e.by_game == 2 && S.e.given == 1);
    game(); FACTOR(LUCIA) = 0.5f; PLAYER = P[LUCIA].ped; seconds(1); assert(!S.g.at);
    game(); used(); seconds(40); takes(1); assert(HP(JASON) == 65 && !S.g.took_at); game(); takes(1); assert(HP(JASON) == 98 && !S.g.took_at);
    /* a script that wants him dead gets it, with every health and full health, whatever is owed: nothing used since, a wheel open, a use not paid yet, right after
       the game's own two prices. A little more than 0 is no price either when it would be more prices than baggies; and a heal is none, however big */
    for (int full = 130; full <= 170; full += 40) for (int hp = 1; hp <= full; hp++) for (int when = 0; when < 5; when++) {
        game(); AT(P[JASON].health, 0x48, float) = HP(JASON) = full; if (when) used();
        if (when == 2) UI_FLAGS = 4;
        if (when == 3) wheel_use(JASON);
        if (when == 4) { seconds(5); game_use(2, 0, 0); }
        frames(3, 5); HP(JASON) = hp; int owing = (int)S.g.owing; u32 by_game = S.e.by_game, took_at = S.g.took_at;
        assert(owing == (when > 0 && when < 4)); script(JASON, 0); assert(HP(JASON) == 0 && (int)S.g.owing == owing && S.g.took_at == took_at && S.e.by_game == by_game);
        HP(JASON) = hp; script(JASON, 9999); assert(HP(JASON) == full && S.g.took_at == took_at); HP(JASON) = hp; script(JASON, hp); assert(HP(JASON) == hp && S.g.took_at == took_at);
        if (when < 3 && 2 * (hp - 1) > 3 * full / 4) { script(JASON, 1); assert(HP(JASON) == 1 && (int)S.g.owing == owing); }   /* two prices or more, one owed */
    }
    game(); wheel_use(JASON); for (int to = 131; to < 40000; to += 7) script(JASON, to); assert(!S.g.took_at && S.e.waits); seconds(2); assert(S.e.given == 1 && !S.e.by_game);
    /* what is owed is forgotten after a minute: another item with the same price is paid in full then */
    game(); used(); seconds(55); UI_FLAGS = 4; frames(20, 5); takes(1); assert(HP(JASON) == 98 && !S.g.owing);
    game(); used(); seconds(61); said(""); assert(S.g.owing == 1); UI_FLAGS = 4; frames(20, 5); takes(1); assert(HP(JASON) == 65 && !S.g.took_at && silent());
    game(); used(); seconds(45); used(); seconds(45); UI_FLAGS = 4; frames(20, 5); takes(1); assert(HP(JASON) == 65 && S.g.owing == 1);   /* counted from the last one */
    /* another ped, a load, a death: nothing is owed any more */
    game(); used(); PLAYER = P[LUCIA].ped; seconds(1); PLAYER = P[JASON].ped; seconds(1); assert(!S.g.owing); game_use(2, 0, 0); assert(HP(JASON) == 97 - 64);
    game(); used(); HP(JASON) = 0; frames(2, 20); assert(!S.g.owing && !S.e.until && S.e.by_game == 0);
    /* tick is never called again: the drain ends by its time alone */
    game(); used(); TIMER += 29000; assert(near(drain(-1, P[JASON].stamina), -0.5f)); TIMER += 1000; assert(drain(-1, P[JASON].stamina) == -1.0f);
    /* the records: other numbers are taken as they are, wrong ones give nothing */
    game(); record(3, 0x7f11f05f, 0x6791aa85, 20, 60); record(1, 0x4ea13e37, 0x657862a6, 50, 0); record(0, 0x211952e8, 0x283bf6dd, -10, 0); used();
    assert(near(STAMINA(JASON), 44) && HP(JASON) == 117 && near(sprint_loss(4), 9.6f)); seconds(50); assert(S.e.until); seconds(8); assert(!S.e.until);
    for (int bad = 0; bad < 11; bad++) {
        game();
        if (bad == 0) DATABASE = 0;
        if (bad == 1) AT(items + 0x68, 0, u32)++;
        if (bad == 2) AT(database, 0x60, u16) = 0;
        if (bad == 3) AT(items + 0x68, 0x60, u16) = 4;
        if (bad == 4) record(3, 0x7f11f05f, 0x6791aa85, 100, 30);
        if (bad == 5) record(3, 0x7f11f05f, 0x6791aa85, 50, 0);
        if (bad == 6) record(3, 0x7f11f05f, 0x6791aa85, 50, 100000);
        if (bad == 7) record(0, 0x211952e8, 0x283bf6dd, 25, 0);
        if (bad == 8) record(1, 0x4ea13e37, 0x657862a6, __builtin_nanf(""), 0);
        if (bad == 9) record(3, 0x7f11f05f, 0x6791aa85, 0, 30);
        if (bad == 10) record(1, 0x4ea13e37, 0x657862a6, -5, 0);
        used(); assert(S.e.unread == 1 && !S.e.given && !S.e.until && !healths && !bars && near(STAMINA(JASON), 20) && said("NO EFFECT given") && !strncmp(checked, "Coke Baggie 0 2 owned, 2 counted, 1 used", 40));
    }
    /* no player yet, a ped without a health part or a bag */
    memset(&S, 0, sizeof S); PLAYER = 0; seconds(1); assert(!S.n.uses && !S.ped);
    game(); AT(P[JASON].holder, 0x18, u8 *) = 0; seconds(2); assert(S.n.count == -1 && silent() && strstr(checked, "1 the number owned is not known now")); AT(P[JASON].part, 0x20, u8 *) = P[JASON].block;
#if BAGGIE_ACTION
    /* he moves at once, the baggie as the item and another item's key; the effect comes at that action's moment */
    #define BEGIN (answer = able = foot = stops_it = 1, asks = asked_first = stops = 0, remove("/data/leonida-ee/anim.txt"), game(), baggie_tick())
    BEGIN; assert(S.a.item == BAGGIE && S.a.key == 0x995F2F8D && S.a.moment == 1300 && S.a.limit == 7000 && said("") && !asks);
    wheel_use(JASON); frames(3, 20); assert(asks == 1 && asked[0] == BAGGIE && !asked[1] && asked[2] == ~0u && asked[3] == 0x995F2F8D && !asked[4] && !asked[31] && !S.e.given);
    { u32 at = S.a.since; while (!S.e.given) { frames(1, 20); assert(TIMER - at < 1400); } assert(TIMER - at >= 1300); }
    assert(said("animation 0 started, pills") && S.a.key == 0x731E643F); seconds(1); task = 0; frames(2, 20); assert(!S.a.runs && said("animation 0 over after 2") && !stops && S.e.given == 1 && HP(JASON) == 97);
    baggie_tick(); assert(silent()); wheel_use(JASON); seconds(3); assert(asks == 2 && asked[3] == 0x731E643F && S.e.given == 2 && said("animation 1 started, vape"));   /* the next use, the next one */
    /* one that does not end is told to, and when it does not even then, none is started again; the effects go on */
    BEGIN; wheel_use(JASON); seconds(6); assert(!stops && S.a.runs); seconds(2); assert(stops == 1 && !S.a.runs && !S.a.stuck && said("told to end after 70"));
    wheel_use(JASON); seconds(3); assert(asks == 2 && S.e.given == 2 && stops == 1); seconds(6); assert(stops == 2);
    BEGIN; stops_it = 0; wheel_use(JASON); seconds(12); assert(stops == 1 && S.a.stuck && !S.a.runs && said("DID NOT END")); wheel_use(JASON); seconds(3); assert(asks == 1 && S.e.given == 2 && S.a.not_now == 1); task = 0; wheel_use(JASON); seconds(3); assert(asks == 1 && S.a.not_now == 2);
    /* a task that comes some frames after the call is not over before it began */
    BEGIN; wheel_use(JASON); frames(1, 20); task = 0; frames(10, 20); assert(S.a.runs); task = 1; seconds(1); assert(S.a.runs); task = 0; frames(2, 20); assert(!S.a.runs);
    /* not on foot, the game says no, the start says no, something in his hand: only the effect, at its usual second */
    for (int i = 0; i < 4; i++) {
        BEGIN; if (i == 0) foot = 0; if (i == 1) able = 0; if (i == 2) answer = 0; if (i == 3) task = 1;
        wheel_use(JASON); { u32 at = TIMER; while (!S.e.given) { frames(1, 20); assert(TIMER - at < 1100); } }
        assert(asks == (i == 2) && !S.a.runs && !stops && !S.a.started && (i == 3 ? S.a.not_now : S.a.refused) == 1 && said(i == 3 ? "another item in his hand" : "says not now"));
    }
    /* a death, another ped, a load in it: nothing is left of it */
    BEGIN; wheel_use(JASON); frames(5, 20); HP(JASON) = 0; seconds(1); assert(!S.a.runs && !S.a.wanted && !S.e.given); HP(JASON) = 130; task = 0; seconds(12); assert(!stops && !S.e.given && asks == 1);
    /* a use that was none: he moved, but there is no effect. The game gives its own effect: ours stays out, the player pays once */
    BEGIN; wheel_use(JASON); frames(5, 20); BAGGIES(JASON)++; seconds(3); assert(S.d.back == 1 && !S.e.given);
    BEGIN; wheel_use(JASON); frames(5, 20); FACTOR(JASON) = 0.5f; seconds(4); assert(!S.e.given && S.e.by_game == 1);
    /* a try without a baggie: he moves, nothing else */
    BEGIN; S.a.now = 1; seconds(3); assert(asks == 1 && S.a.runs && !S.e.given && !S.n.uses && !healths && S.a.key == 0x995F2F8D); task = 0; seconds(3); assert(asks == 1 && !S.a.runs);
    baggie_tick(); answer = 0; remove("/data/leonida-ee/anim.txt");
#endif
    /* the count: the log tells it before anything is used, and a count that is wrong is WRONG for the rest of the game */
    game(); BAGGIES(JASON)++; g_bg.rest = 0; baggie_tick(); assert(strstr(checked, "1 4 owned, 3 counted")); seconds(1); assert(said("the player owns 4, our code counts 4") && silent());
    game(); PLAYER = P[LUCIA].ped; BAGGIES(LUCIA) = 1; seconds(1); assert(said("the player owns 1, our code counts 1"));
    game(); blind = 1; S.n.count = -1; seconds(1); assert(silent() && strstr(checked, "1 3 owned, 0 counted")); seconds(1); assert(silent()); seconds(1); assert(said("WRONG, the player owns 3 and our code counts 0") && silent());
    wheel_use(JASON); wheel_use(JASON); wheel_use(JASON); seconds(5); baggie_tick(); assert(!strncmp(checked, "Coke Baggie 0 our code counted 0 while the player owned 3, 0 used", 65));
    game(); for (int i = 0; i < 30; i++) { BAGGIES(JASON) = 3 + i % 2; frames(5, 20); baggie_tick(); assert(checked[12] == '1'); }   /* a number that moves is not yet a wrong count */
    game(); blind = 1; S.n.count = -1; for (int i = 0; i < 6; i++) { BAGGIES(JASON) = 3 + i % 2; seconds(1); baggie_tick(); assert(checked[12] == '1'); }
    game(); seconds(1); g_bg.rest = 0; unreadable = (uint64_t)P[JASON].stack[2]; assert(silent() && strstr(checked, "1 the number owned is not known now")); unreadable = (uint64_t)P[JASON].inventory + 0x78; assert(silent()); unreadable = 0;
    AT(P[JASON].bag, 0x10, u16) = 0; assert(bg_owned((uint64_t)P[JASON].inventory) == 0); static u8 *many[513]; for (int i = 0; i < 513; i++) many[i] = P[JASON].stack[1];
    AT(P[JASON].bag, 8, void *) = many; AT(P[JASON].bag, 0x10, u16) = 512; assert(bg_owned((uint64_t)P[JASON].inventory) == 3 * 512); AT(P[JASON].bag, 0x10, u16) = 513; assert(bg_owned((uint64_t)P[JASON].inventory) == -1);
    game(); PLAYER = 0; seconds(1); assert(silent() && strstr(checked, "not known now"));
    /* it is counted when there is a reason, else every 10 s; and it stops soon when the game goes in the middle of it */
    game(); baggie_tick(); reads = 0; seconds(1); logged[0] = 0; for (int i = 0; i < 30; i++) baggie_tick();
    assert(!logged[0]);
    assert(reads == 3 * 8); BAGGIES(JASON)--; seconds(1); reads = 0; baggie_tick(); assert(reads == 8 && g_bg.owned == 2);
    for (int i = 0; i < 513; i++) many[i] = P[JASON].stack[1];
    AT(P[JASON].bag, 8, void *) = many; AT(P[JASON].bag, 0x10, u16) = 512; reads = 0; reads_left = 100; assert(bg_owned((uint64_t)P[JASON].inventory) == -1 && reads < 120); reads_left = 1 << 30;
    /* the count falls late, up to 1.5 s after the wheel closed, with 5 of our runs a second */
    for (int ms = 0; ms <= 1200; ms += 50) { game(); UI_FLAGS = 4; frames(20, 5); UI_FLAGS = 0; frames(ms / 50, 50); BAGGIES(JASON)--; frames(3, 180); assert(S.n.uses == 1); seconds(2); assert(S.e.given == 1); }
    /* the count is wrong for up to a second: no effect, and the log tells it; the next real use counts */
    for (int ms = 5; ms < 900; ms += 40) {
        game(); BAGGIES(JASON) = 1; seconds(1); UI_FLAGS = 4; frames(20, 5); BAGGIES(JASON) = 0; frames(4, ms / 4 + 1); BAGGIES(JASON) = 1; frames(20, 5); UI_FLAGS = 0; seconds(3);
        assert(!S.e.given && !healths && S.d.back == S.n.uses && HP(JASON) == 130 && (!S.d.back || said("the count is up again a second later, so that was no use")));
    }
    assert(S.d.back == 1); wheel_use(JASON); seconds(2); assert(S.e.given == 1);
    game(); wheel_use(JASON); AT(P[JASON].holder, 0x18, u8 *) = 0; seconds(2); assert(!S.e.given && S.d.back == 1);
    /* gone while our code did not look: a hitch right after the Cross, a pause, just before the wheel; not another ped's number */
    game(); UI_FLAGS = 4; frames(20, 5); UI_FLAGS = 0; frames(2, 20); cpu += 2 * BREAK_TICKS; BAGGIES(JASON)--; seconds(2); assert(!S.n.uses && !S.e.given && said("1 gone while our code did not look") && strstr(checked, "1 unseen") && silent());
    game(); UI_FLAGS = 0x100; frames(5, 1); BAGGIES(JASON) = 1; UI_FLAGS = 0; seconds(1); assert(said("2 gone while our code did not look"));
    game(); BAGGIES(LUCIA) = 0; PLAYER = P[LUCIA].ped; seconds(1); PLAYER = P[JASON].ped; seconds(1); assert(!S.d.unseen);
    game(); HP(JASON) = 0; frames(2, 20); BAGGIES(JASON) = 0; HP(JASON) = 130; seconds(1); assert(!S.d.unseen);
    game(); PLAYER = P[NEW_JASON].ped; BAGGIES(NEW_JASON) = 1; seconds(1); assert(!S.d.unseen);
    /* another ped, or dead, in the frame between giving and reading: no numbers of somebody else */
    game(); wheel_use(JASON); while (!S.e.look) { frames(1, 20); } PLAYER = P[LUCIA].ped; frames(1, 20); assert(S.e.given == 1 && !S.e.look && said("effect 1 given; its numbers were not read") && silent());
    game(); wheel_use(JASON); while (!S.e.look) { frames(1, 20); } HP(JASON) = 0; frames(3, 20); assert(S.e.given == 1 && said("its numbers were not read"));
    /* the log tells what the game made of it, not what we asked for */
    game(); wheel_use(JASON); while (!S.e.look) { frames(1, 20); } assert(!S.e.given); HP(JASON) = 99; STAMINA(JASON) = 41; frames(1, 20); assert(said("stamina 20.0 to 41.0 of 48.0") && strstr(logged, "health 130 to 99"));
    /* the payload: once per game, taken over from an earlier Leonida, another mod's code in the way */
    int w = writes; assert(silent() && writes == w);
    game(); used(); memset(&g_bg, 0, sizeof g_bg); assert(said("its code is still in") && !strstr(logged, "noticed"));
    g_pid++; state_now = -1; assert(said("other code is in its place") && !strncmp(checked, "Coke Baggie 0 its code is not in", 32)); assert(silent());
    g_pid++; state_now = 0; write_fails = 1; assert(said("it could not be written") && silent());
    write_fails = 0; g_pid++; g_own = 0; g_own_pending = 1; w = writes; assert(silent() && !strncmp(checked, "Coke Baggie 2 its memory block is not made yet", 45));
    g_own_pending = 0; assert(said("its code is not in: its memory block could not be made. A used baggie does nothing") && !strncmp(checked, "Coke Baggie 0", 13) && silent() && writes == w);
    g_own = 1; g_pid++; memset(&S, 0, sizeof S); state_now = 0; assert(said("its code is in") && strstr(checked, "0 its code is in and never ran"));
    puts("the baggie: use, sale, skim, pause, load, switch, death, Adrenaline, the game's own effect, records, log");
}
