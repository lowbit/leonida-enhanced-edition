/* The build that brings the game to give the Coke Baggie's own effect (BAGGIE_REAL): the shipped game side (baggie/baggie.c with real.h) in a small model of the
   game's two natives, its event and its item script, and the payload's side (baggie_real.h, item_script.h) on the same memory. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include "pline.h"
#define BAGGIE_REAL 1
static unsigned long long cpu, clock_now(void);
#define CLOCK clock_now()
#include "baggie/baggie.c"
struct state S;
u8 *PLAYER, BAR_ON;
u32 TIMER, UI_FLAGS;
u8 *TYPES; u16 N_TYPES;

static _Alignas(16) u8 ped[0x100], other[0x100], factor[0x40], part[0x30], block[0x70], health[0x60], holder[0x20], inventory[0x80], bag[0x18], stack[0x48], item[0x10], action[0x50], types[3 * 0x48];
static u8 *stacks[1] = { stack };
#define COUNT AT(stack, 0x18, i64)
#define HP AT(health, 0x50, float)
#define FACTOR AT(factor, 0x38, float)
static int locked, spins, let_go;                               /* let_go: the payload lets the script thread go after so many looks, 0 = never */
void lock(void *l) { (void)l; assert(!locked); locked = 1; }
void unlock(void *l) { (void)l; assert(locked); locked = 0; }
u8 *factor_of(u32 p) { assert(p == 0x60001); return factor; }
static int health_asked;
u8 *health_of(u32 p) { assert(p == 0x60001); health_asked++; return part; }
u8 *bag_of(u32 p) { assert(p == 0x60001); return holder; }
i64 item_count(u8 *inv, u32 it, u32 group) { assert(inv == inventory && it == BAGGIE && group == 0x4EDDCF4E && locked); return COUNT; }
void handle_of(u8 *p, u64 h[2], u32 kind) { (void)p; (void)h; (void)kind; assert(!"nothing to call"); }
static unsigned long long clock_now(void) {
    if (S.t.hold == 2) { cpu += 20000000; if (++spins == let_go) S.t.hold = 0; }
    return cpu;
}

/* ---- the game: its selector has actions for these keys; a use sends its event only with one that plays */
enum { OWN = 0x51A934CE, PILLS = 0x995F2F8D, ADRENALINE = 0x515B8AA4 };
static int busy, plays, uses_seen, had; static u32 item_seen, key_seen;
static u64 native(void (*lock_call)(void *, struct call *, u32), u32 start, const u32 *what) {   /* {ped, ped, what} -> yes or no; they lock, read, answer, unlock */
    u64 args[3] = { 1, 7, (u64)what }, ret[1] = { 99 };
    lock_call(0, &(struct call){ args, ret, 0 }, start); assert(locked);
    const u32 *w = (const u32 *)args[2];
    if (w) { item_seen = w[0]; key_seen = w[3]; for (int i = 0; i < 24; i++) assert(i == 0 || i == 3 || w[i] == (what[i])); }
    ret[0] = w && !busy;
    answered(0); assert(!locked);
    return ret[0];
}
static void effects(void);
static void report(u8 *who, u32 phase, u32 it, u32 used) {      /* the sender, and the script that gets it: an effect only for a use that is said to be one */
    struct { u64 prop; const u8 *action; u32 item, x, used, y[4]; } info = { 0, action, it, 7, used, { 7, 7, 7, 7 } };
    event(who, phase, (u8 *)&info);
    assert(info.item == it && info.x == 7 && info.y[0] == 7 && (info.used == used || !info.used));
    had = phase == 2 && info.used == 1;
    if (had && who == ped && it == BAGGIE) effects();
}
static void frames(int n, int ms) { for (; n--; TIMER += (u32)ms) { cpu += 26000000; tick(0); assert(locked); unlock(0); tick(0); unlock(0); } }
static void seconds(int s) { frames(s * 50, 20); }
static void effects(void) { HP -= 42; FACTOR = 0.5f; uses_seen++; }
static u8 script[0x300000];                                     /* a script module; its code begins at +0x180 */
enum { PLACE = 0x1F0000 - 7 };                                  /* over the border of two pieces of the search */
static int use(void) {                                          /* the item script's function "use item" */
    u32 what[24], before[24];
    for (u32 i = 0; i < 24; i++) what[i] = 0x1000 + i;
    what[0] = BAGGIE; what[1] = 0; what[2] = ~0u; what[3] = OWN; memcpy(before, what, sizeof what);
    if (!native(asked, 0, what)) return 0;
    UI_FLAGS = 4; frames(20, 5);
    if (script[0x180 + PLACE + 17] == 0xb7) { COUNT--; effects(); }
    else { if (!native(asked, 1, what)) return 0; COUNT--; }
    assert(!memcmp(what, before, sizeof what));                 /* what the script handed over is as it was */
    frames(2, 5); UI_FLAGS = 0;
    report(ped, 0, BAGGIE, 0);
    if (key_seen != OWN && plays && script[0x180 + PLACE + 17] != 0xb7) { seconds(2); report(ped, 2, BAGGIE, 1); }
    seconds(1);
    return 1;
}

/* ---- the payload's side */
static char logged[16384], way_checked[256];
static int g_own = 1, g_own_pending, state_now, stopped, stops, no_stop, slow, writes, deaf; static pid_t g_pid = 5; static uint64_t g_base = 0x7f0000000, g_cr3 = 7;
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { size_t k = strlen(logged); va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k, f, a); va_end(a); }
static void lg_step(const char *w) { lg("%s", w); }
static void check_value(const char *n, int ok, const char *f, ...) { va_list a; va_start(a, f); if (strstr(n, "way")) { assert(ok == CHECK_OK); vsnprintf(way_checked, sizeof way_checked, f, a); } va_end(a); }
static void check_ran(const char *n, uint32_t c) { (void)n; (void)c; }
static int64_t now_ms(void) { return (int64_t)(cpu / 1600000); }
static int closing, late, close_after; static uint64_t close_at;   /* the game's page tables are gone, its number is not yet; reads since then; it closes in the wait after so many looks, or at a read there */
static uint64_t proc_cr3(pid_t p) { return p == g_pid && !closing ? g_cr3 : 0; }
static int own_gone(pid_t p) { return p != g_pid || closing; }
static int game_stop(void) { if (no_stop) return -1; stopped = 1; stops++; if (slow) S.t.hold = 0; return 0; }
static void game_cont(void) { assert(stopped); stopped = 0; }
static int usleep_(unsigned us) { (void)us; if (close_after && !--close_after) closing = 1; if (S.t.hold == 1 && slow < 2) S.t.hold = 2; return 0; }   /* the game's next frame */
#define usleep usleep_
static uint64_t far;                                           /* the code this much further behind the module's head */
static uint64_t at_module = 0x0804113ull << 20 & ~0x1FFFFFull, second; static int copies = 1;
static int phys_rw(uint64_t a, void *b, size_t n, int wr) {
    u64 off = a - g_base - 0xE817000;
    late += closing; if (close_at && a == close_at) closing = 1;
    if (off < sizeof S) { assert(off + n <= sizeof S && (!wr || off == offsetof(struct state, t.key) || off == offsetof(struct state, t.hold))); if (wr) memcpy((u8 *)&S + off, b, n); else memcpy(b, (u8 *)&S + off, n); return 0; }
    if (a >= 0x080000000000ull && a < 0x090000000000ull) {
        if (second && a == second + 0xE8) { memcpy(b, &(u64){ second + 0x180 }, 8); return 0; }
        if (far && a >= at_module + far) a -= far;
        if (second && a - second < sizeof script) a = a - second + at_module;
        off = a - at_module; if (off >= sizeof script || off + n > sizeof script) return -1;
        if (wr) { assert(stopped && S.t.hold == 2 && off == 0x180 + PLACE + 17 && n == 14); writes++; if (!deaf) memcpy(script + off, b, n); } else memcpy(b, script + off, n);
        return 0;
    }
    assert(!wr); memcpy(b, (void *)a, n); return 0;
}
static int live_state(const struct pline *l, int n) { (void)l; (void)n; return state_now; }
static int live_write(const struct pline *l, int n, int on) { assert(n > 6 && l[n - 6].n == 5 && on); state_now = 1; return 0; }
#define N_LINES(l) (int)(sizeof l / sizeof l[0])
#define DIR_ "."                                               /* a folder of its own: the tests of both versions run at once */
#include "baggie.h"
static int said(const char *s) { logged[0] = 0; baggie_tick(); return strstr(logged, s) != NULL; }
static void way(const char *w) { FILE *f = fopen(BG_WAY_FILE, "w"); assert(f); fputs(w, f); fclose(f); }
static void game(void) {
    memset(&S, 0, sizeof S); memset(health, 0, sizeof health); memset(script, 0xEE, sizeof script);
    AT(ped, 0x9C, u32) = 0x60001; AT(other, 0x9C, u32) = 0x60002; FACTOR = 1; HP = 159.9f; AT(health, 0x48, float) = 170; AT(action, 8, u32) = 0x5B1EC812; AT(action, 0x48, u32) = 0x6D05AAFC;
    for (int i = 0; i < 3; i++) { AT(types, i * 0x48, u32) = i == 1 ? 0x6D05AAFC : 0x10 + (u32)i; AT(types, i * 0x48 + 0x24, i32) = i == 1 ? 1 : 9; }
    TYPES = types; N_TYPES = 3;
    AT(part, 0x20, u8 *) = block; AT(block, 0x68, u8 *) = health; AT(holder, 0x18, u8 *) = inventory; AT(inventory, 0x78, u8 *) = bag; AT(bag, 8, void *) = stacks; AT(bag, 0x10, u16) = 1;
    COUNT = 5; AT(stack, 0x38, u8 *) = item; AT(stack, 0x40, u32) = 0xDFB35A06; AT(item, 8, u32) = BAGGIE;
    AT(script, 0, u64) = g_base + BG_SCRIPT_VT; AT(script, 0xE8, u64) = at_module + 0x180 + far; AT(script, 0xF8, u32) = sizeof script - 0x180;
    for (int i = 0; i < copies; i++) memcpy(script + 0x180 + PLACE + 0x1000 * i, IS_BEFORE IS_GAMES IS_AFTER, 45);
    PLAYER = ped; UI_FLAGS = 0; TIMER = 5000; locked = busy = uses_seen = had = spins = let_go = no_stop = slow = writes = closing = late = close_after = 0; close_at = 0; plays = 1; second = 0; key_seen = item_seen = 0;
    logged[0] = 0; g_pid++; state_now = 0; seconds(3); baggie_tick(); assert(state_now == 1);
}

int main(void) {
    static const struct { const char *w; u32 key; } KEYS[] = { { "pills", PILLS }, { "vape", 0x731E643F }, { "adrenaline", ADRENALINE }, { "energy", 0x208050A0 } };
    char own[] = "/tmp/baggie-XXXXXX"; assert(mkdtemp(own) && !chdir(own));
    /* without the file: Adrenaline. The script's place is looked for and told, nothing is written to it */
    game(); assert(S.t.key == ADRENALINE && strstr(logged, "the way is now \"adrenaline\"") && strstr(logged, "the player owns 5") && strstr(logged, "in the item script: 1 times in 1 script modules") && !strstr(logged, "may he use it") && !writes);
    /* another item's key: the game gets the baggie with it and gives the effect; the script's own struct stays */
    for (int i = 0; i < 4; i++) {
        way(KEYS[i].w); game(); assert(S.t.key == KEYS[i].key && use() && item_seen == BAGGIE && key_seen == KEYS[i].key && uses_seen == 1 && COUNT == 4);
        assert(said("start 1 with the key") && strstr(logged, "the game says yes") && strstr(logged, "reports the use, 20") && strstr(logged, "action 5b1ec812 in 1 draws, nothing in his hand, 1 times") && !strstr(logged, "AGAIN"));
        seconds(6); assert(said("RESULT with") && strstr(logged, "reported 1 times of 1 (0 more kept from the script, kinds 5), health 159.9 to 117.9, drain factor 1.000 to 0.500: THE BAGGIE'S OWN EFFECT") && !said("RESULT"));
        assert(S.n.uses == 1 && !S.e.given && !S.e.waits && !writes);   /* nothing of ours is given */
    }
    /* its own key, and nothing changed: no event, no effect, and it is told after 15 s; back to pills it works again */
    way("own"); game(); assert(use() && key_seen == OWN && S.t.what[3] == OWN && !uses_seen); seconds(10); assert(!said("RESULT")); seconds(5); assert(said("reported 0 times of 1 (0 more kept from the script, kinds 1), health 159.9 to 159.9, drain factor 1.000 to 1.000: no effect"));
    way("none"); assert(said("the way is now \"none\"") && !S.t.key); memset(S.t.what, 0, sizeof S.t.what); assert(use() && key_seen == OWN && S.t.put == OWN && !S.t.what[0] && !uses_seen);
    way("pills\n"); baggie_tick(); assert(use() && uses_seen == 1);
    /* half a word, no word: the way stays */
    way("pil"); assert(!said("the way is now") && S.t.key == PILLS); way(""); assert(!said("the way is now") && S.t.key == PILLS);
    /* the game says no: to the question nothing happens, the baggie stays; the other answer is told once */
    way("pills"); game(); use(); baggie_tick(); busy = 1; assert(!use() && COUNT == 4 && said("The game says no") && !use() && !said("The game says")); busy = 0; assert(use() && said("The game says yes") && COUNT == 3);
    game(); busy = 1; assert(!use() && said("The game says no")); { u32 b[24] = { BAGGIE, 0, ~0u, OWN }; assert(!native(asked, 1, b) && S.t.starts == 1 && !S.t.started && !S.t.at); }
    /* other items, no item, another ped, another kind of event, a use that was not: not ours */
    game(); { u32 w[24] = { 0xA6D437AF, 0, ~0u, PILLS }, b[24] = { BAGGIE, 0, ~0u, PILLS }; native(asked, 0, w); assert(key_seen == PILLS && !S.t.asks); w[3] = OWN; native(asked, 1, w); assert(key_seen == OWN && item_seen == 0xA6D437AF && !S.t.starts);
        native(asked, 1, b); assert(!S.t.starts && !S.t.what[0]); assert(!native(asked, 1, 0) && !S.t.at); }
    report(other, 2, BAGGIE, 1); report(ped, 2, 0xA6D437AF, 1); assert(!S.t.used && !S.t.phases); report(ped, 2, BAGGIE, 0); report(ped, 3, BAGGIE, 1); assert(!S.t.used && S.t.phases == 0xC); report(ped, 2, BAGGIE, 1); assert(S.t.used == 1);
    /* one use reported again: kept from the script, told, the price is paid once; the next baggie gets its own */
    way("pills"); game(); use(); baggie_tick(); assert(uses_seen == 1); seconds(1); report(ped, 2, BAGGIE, 1); report(ped, 2, BAGGIE, 1); assert(!had && uses_seen == 1 && S.t.used == 1 && S.t.held == 2 && S.t.held_at == TIMER);
    assert(said("reports the same use AGAIN, 4") && !strstr(logged, "in 1 draws") && !said("AGAIN")); seconds(6); assert(said("reported 1 times of 1 (2 more kept from the script, kinds 5), health 159.9 to 117.9"));
    assert(use() && uses_seen == 2 && had && S.t.used == 1 && !S.t.held);
    /* two baggies within 3 s: each start is a use of its own. The count that goes down after the first report does not make a second use of it. Kinds are those of this use */
    { u32 b[24] = { BAGGIE, 0, ~0u, OWN }; game(); report(ped, 3, BAGGIE, 1); native(asked, 1, b); assert(!S.t.phases); report(ped, 2, BAGGIE, 1); assert(had); seconds(1); native(asked, 1, b); assert(!S.t.used); report(ped, 2, BAGGIE, 1); assert(had && uses_seen == 2);
      game(); UI_FLAGS = 4; frames(20, 5); native(asked, 1, b); report(ped, 2, BAGGIE, 1); COUNT--; frames(2, 5); UI_FLAGS = 0; seconds(1); assert(S.n.uses == 1 && S.t.used == 1); report(ped, 2, BAGGIE, 1); assert(!had && S.t.held == 1); }
    /* a second baggie into the action of the first: both are reported, both count, and only what comes above that is kept back. Also when the count goes down late */
    { u32 b[24] = { BAGGIE, 0, ~0u, OWN }; way("pills"); game(); native(asked, 1, b); assert(S.t.allowed == 1); seconds(1); native(asked, 1, b); report(ped, 2, BAGGIE, 1); assert(had); report(ped, 2, BAGGIE, 1); assert(had && uses_seen == 2 && !S.t.held);
      report(ped, 2, BAGGIE, 1); assert(!had && uses_seen == 2 && S.t.held == 1); seconds(6); assert(said("reported 2 times of 2 (1 more kept"));
      game(); native(asked, 1, b); report(ped, 2, BAGGIE, 1); native(asked, 1, b); report(ped, 2, BAGGIE, 1); assert(had && uses_seen == 2); report(ped, 2, BAGGIE, 1); assert(!had);
      game(); native(asked, 1, b); native(asked, 1, b); seconds(4); UI_FLAGS = 4; frames(20, 5); COUNT--; frames(8, 5); UI_FLAGS = 0; seconds(1); assert(S.n.uses == 1 && S.t.allowed == 2 && TIMER - S.t.at < 2000); report(ped, 2, BAGGIE, 1); assert(had); report(ped, 2, BAGGIE, 1); assert(had); report(ped, 2, BAGGIE, 1); assert(!had);
      /* one that was never reported counts for a minute, a reported one not at all, nor does one of several draws; a use without a start may be reported once */
      game(); native(asked, 1, b); TIMER += 59999; native(asked, 1, b); assert(S.t.allowed == 2); TIMER += 60000; native(asked, 1, b); assert(S.t.allowed == 1); S.t.used = 3; native(asked, 1, b); assert(S.t.allowed == 1 && !S.t.used);
      game(); native(asked, 1, b); native(asked, 1, b); report(ped, 2, BAGGIE, 1); native(asked, 1, b); assert(S.t.allowed == 2);   /* two, one reported, a third */
      game(); native(asked, 1, b); S.t.at = 0; native(asked, 1, b); assert(S.t.allowed == 1); game(); UI_FLAGS = 4; frames(20, 5); COUNT--; frames(8, 5); UI_FLAGS = 0; seconds(1); assert(S.n.uses == 1 && S.t.allowed == 1 && S.t.at); }
    /* the health part is asked for once a frame, and what step() looked at is what is used */
    game(); health_asked = 0; frames(1, 20); assert(health_asked == 1);
    /* the words of the result: Adrenaline's own effect would lower the factor too, but takes no health */
    { static const struct { float hp, factor; const char *w; } R[] = { { 58, .5f, "THE BAGGIE'S OWN EFFECT" }, { 69, .5f, "THE BAGGIE'S OWN EFFECT" }, { 70, .5f, "only the drain factor, NOT the baggie's effect" }, { 58, 1, "only health was lost, NOT the baggie's effect" }, { 70, 1, "no effect" } };
      for (int i = 0; i < 5; i++) assert(!strcmp(bg_verdict(&(struct bg_state){ .hp_was = 100, .hp_low = R[i].hp, .before = 1, .factor_low = R[i].factor }), R[i].w)); }
    /* another item's second report, and one without a use of ours that is known: as the game sent it */
    game(); report(ped, 2, 0xA6D437AF, 1); assert(had); report(ped, 2, 0xA6D437AF, 1); assert(had); S.t.at = 0; S.t.used = 1; report(ped, 2, BAGGIE, 1); assert(had && !S.t.held);
    /* an action of several draws: every report goes on. No action, no table, not in it: as one of one draw */
    game(); AT(types, 0x48 + 0x24, i32) = 3; use(); report(ped, 2, BAGGIE, 1); assert(had && S.t.used == 2 && S.t.draws == 3 && said("in 3 draws, nothing in his hand, 2 times"));
    for (int i = 0; i < 3; i++) { game(); AT(types, 0x48 + 0x24, i32) = 3; if (i == 0) TYPES = 0; else if (i == 1) N_TYPES = 1; else AT(action, 0x48, u32) = 5; use(); report(ped, 2, BAGGIE, 1); assert(!had && S.t.held == 1 && !S.t.draws); }
    AT(types, 0x48 + 0x24, i32) = -1; TYPES = types; N_TYPES = 3; AT(action, 0x48, u32) = 0x6D05AAFC; report(ped, 2, BAGGIE, 1); assert(!had && S.t.draws == -1);
    { u8 info[0x30] = { 0 }; game(); use(); AT(info, 0x10, u32) = BAGGIE; AT(info, 0x18, u32) = 1; event(ped, 2, info); assert(!AT(info, 0x18, u32) && !S.t.draws); }
    /* a death or another ped ends the watch */
    game(); use(); HP = 0; frames(2, 20); assert(!S.t.at); HP = 159.9f; seconds(20); assert(!said("RESULT"));

    /* the item script: changed with the game stopped and its script thread in our code, the effect at once; put back for another way */
    way("script"); game(); assert(writes == 1 && !stopped && !S.t.hold && strstr(logged, "the item script is changed") && strstr(way_checked, "script; asked for a start 0 times, item script changed"));
    assert(!memcmp(script + 0x180 + PLACE, IS_BEFORE IS_OURS IS_AFTER, 45)); assert(!said("item script")); assert(use() && uses_seen == 1 && !S.t.starts && COUNT == 4); seconds(16); assert(said("RESULT with \"script\": use reported 0 times of 1 (0 more kept from the script, kinds 1), health 159.9 to 117.9, drain factor 1.000 to 0.500: THE BAGGIE'S OWN EFFECT"));
    /* a second one later, without a start: a use of its own. Its values are those before it, also when the count is looked at late */
    assert(use() && uses_seen == 2 && S.t.hp > 117 && S.t.hp < 118 && S.t.hp_low < 76); seconds(6); UI_FLAGS = 4; frames(20, 5); HP = 159; FACTOR = 1; seconds(4); COUNT--; effects(); S.t.was_at = TIMER - 999; frames(4, 5); UI_FLAGS = 0; seconds(1);
    assert(S.n.uses == 3 && S.t.hp == 159 && S.t.hp_low == 117 && S.e.before == 1 && S.t.factor_low == 0.5f);
    way("pills"); assert(said("the game's again") && writes == 2 && !memcmp(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45) && use() && key_seen == PILLS);
    /* the script loaded again: found again, changed again */
    way("script"); baggie_tick(); assert(writes == 3); at_module += 0x400000; AT(script, 0xE8, u64) = at_module + 0x180; memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45);
    for (int i = 0; i < 11; i++) baggie_tick();
    assert(writes == 4 && script[0x180 + PLACE + 17] == 0xb7);
    /* a Leonida after this one finds its bytes and puts them back */
    way("none"); g_pid++; baggie_tick(); assert(writes == 5 && script[0x180 + PLACE + 17] == 0x3d);
    /* a module whose code lies far behind its head, as one of the eight does: looked through as well */
    way("script"); far = 0x21FD70 - 0x180; game(); assert(writes == 1 && strstr(logged, "1 times in 1")); far = 0x2000001; game(); assert(!writes && strstr(logged, "0 times in 0")); far = 0;
    /* there twice, in two modules, not there, or no module: nothing is written */
    way("script"); copies = 2; game(); assert(!writes && strstr(logged, "2 times in 1")); for (int i = 0; i < 12; i++) baggie_tick(); assert(!writes && !strstr(logged, "could not"));
    copies = 0; game(); for (int i = 0; i < 60; i++) baggie_tick();   /* not found for long: each 5 minutes. Once it is found, the next load is looked for soon again */
    memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45); for (int i = 0; i < 300 && !g_is_at; i++) baggie_tick(); assert(g_is_at); baggie_tick(); assert(writes == 1);
    at_module += 0x400000; AT(script, 0xE8, u64) = at_module + 0x180; memcpy(script + 0x180 + PLACE, IS_GAMES IS_GAMES IS_GAMES, 42); for (int i = 0; i < 30; i++) baggie_tick(); assert(!g_is_at);
    memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45); for (int i = 0; i < 12; i++) baggie_tick(); assert(g_is_at && writes == 2);
    game(); assert(!writes && strstr(logged, "0 times in 1")); for (int i = 0; i < 9; i++) assert(!said("the place in")); assert(said("the place in")); copies = 1;
    game(); writes = 0; g_pid++; second = at_module + 0x1000000; memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45); baggie_tick(); assert(!writes && strstr(logged, "2 times in 2")); second = 0;
    game(); g_pid++; writes = 0; memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45); AT(script, 0, u64)++; baggie_tick(); assert(!writes);
    game(); g_pid++; writes = 0; memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES "\x3e", 32); baggie_tick(); assert(!writes);
    game(); g_pid++; writes = 0; memcpy(script + 0x180 + PLACE, IS_BEFORE "\x3d\x84\x08\x20\xa6\x08\x19\xb7\xc5\x2d\x1a\xcd\xb8\x66" IS_AFTER, 45); baggie_tick(); assert(!writes && strstr(logged, "0 times in 1"));
    game(); g_pid++; writes = 0; memcpy(script + 0x180 + PLACE, "\xd1\x1c\xb8\x66" IS_BEFORE IS_GAMES IS_AFTER, 45); script[0x180 + PLACE + 4] = 0xEE; baggie_tick(); assert(!writes);
    game(); g_pid++; writes = 0; memcpy(script + 0x180 + PLACE, IS_BEFORE IS_GAMES IS_AFTER, 45); script[0x180 + PLACE + 3]++; baggie_tick(); assert(!writes && strstr(logged, "0 times in 1"));
    game(); g_pid++; writes = 0; AT(script, 0xF8, u32) = 0x2000001; baggie_tick(); assert(!writes && strstr(logged, "0 times in 0"));
    /* wherever it is, first and last byte and the borders of the pieces too */
    way("none"); { static const u32 where[] = { 0, 1, 0xFFFF, 0x10000, 0x1002C, 0x20000 - 44, sizeof script - 0x180 - 45 };
        for (int i = 0; i < 7; i++) { copies = 0; game(); memcpy(script + 0x180 + where[i], IS_BEFORE IS_GAMES IS_AFTER, 45); g_pid++; assert(said("1 times in 1") && g_is_at == at_module + 0x180 + where[i] + 17); } } copies = 1;
    /* the game closes while it is looked for: nothing is known, nothing told */
    game(); g_pid++; closing = 1; assert(!said("the place in") && !g_is_at);
    for (int i = 0; i < 3; i++) { game(); g_pid++; close_at = i == 2 ? at_module + 0x180 : (i ? 0x080600000000ull : 0x080400000000ull) + 3 * 0x200000; assert(!said("the place in") && closing && late <= (i == 2 ? 0 : 4) && !g_is_at && !writes); }
    /* or while it waits for the script thread, or before that: not read or written any more */
    way("pills"); game(); way("script"); slow = 2; close_after = 5; stops = 0; said(""); assert(closing && !late && !writes && !stops); game(); assert(g_is_at); closing = 1; late = 0; assert(bg_script(1) == -1 && !late);
    /* written only over the other bytes; what did not arrive counts as not done */
    way("pills"); game(); stopped = 1; S.t.hold = 2; assert(is_write(0) == -1 && !writes); stopped = S.t.hold = 0; way("script"); deaf = 1; assert(said("could not be changed now")); deaf = 0; assert(said("is changed"));
    /* the script thread does not come, or has gone on when the game is stopped, or the game cannot be stopped: not now, and later it is done */
    for (int i = 0; i < 3; i++) {
        way("pills"); game(); way("script"); stops = 0; slow = i == 0 ? 2 : i == 1; no_stop = i == 2; assert(said("could not be changed now") && !writes && !S.t.hold && !stopped && stops == (i == 1)); slow = no_stop = 0; assert(said("is changed") && writes == 1);
    }
    /* the game's side of it: stands until it is let go, or goes on by itself after about 0.1 s; else it does not wait at all */
    game(); S.t.hold = 1; let_go = 3; spins = 0; frames(1, 20); assert(spins == 3 && !S.t.hold); frames(5, 20); assert(spins == 3);
    S.t.hold = 1; let_go = 0; spins = 0; frames(1, 20); assert(spins >= 8 && spins <= 10 && !S.t.hold);
    assert(!remove(BG_WAY_FILE) && !chdir("/") && !rmdir(own)); puts("baggie real: ok"); return 0;
}
