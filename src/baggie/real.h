/* Only with BAGGIE_REAL, in place of effect.h: the game gives the effect itself, and we only make it possible and watch. The payload chooses the way
 * (../baggie_real.h): another item's key (redirect.h), or a change of the game's item script, for which the script thread stands still here.
 * What the game does is told to the payload: its answers, the event by which it reports a use to its script, health and drain factor. */
#include "redirect.h"
enum { OTHER_PED = 2, DIED, HOLD_TICKS = 160000000, RUNS_MS = 60000 };   /* about 0.1 s; an action without a report was still there after 21 s and gone after 65 (measured) */

/* Baggies whose use is not reported yet. One started while the action of the one before still runs goes into that action, and the game then reports both. */
static u32 waiting(void) { const struct trial *t = &S.t; return t->at && TIMER - t->at < RUNS_MS && t->allowed > t->used ? t->allowed - t->used : 0; }
static void began(u32 allowed) {                                 /* a baggie is being used; allowed: so many reports may go to the script */
    struct trial *t = &S.t;
    t->allowed = allowed;
    t->at = TIMER ? TIMER : 1;
    t->used = t->phases = t->held = 0;
    t->hp = t->hp_low = t->was[1].hp;
    S.e.before = t->factor_low = t->was[1].factor;
}
void asked(void *script_lock, struct call *c, u32 start) {       /* instead of the lock call of the two natives; start: 1 = the one that starts */
    struct trial *t = &S.t;
    lock(script_lock);
    t->open = for_baggie(c) ? c : 0;
    if (!t->open) return;
    t->start = start;
    if (start) { t->starts++; t->put = t->key ? t->key : OWN_KEY; }
    else t->asks++;
    if (t->key) with_key(c, t->what, t->key);
}
void answered(void *script_lock) {                               /* instead of the unlock both end with */
    struct trial *t = &S.t;
    if (t->open) {
        u32 yes = *t->open->ret != 0;
        if (t->start) { t->started = yes; if (yes) began(waiting() + 1); }
        else t->can = yes;
    }
    unlock(script_lock);
}
static i32 draws(const u8 *action) {                             /* a cigarette is used in several draws, its script shares the effect out; pills in one */
    u32 type = action ? AT(action, 0x48, u32) : 0;
    for (u32 i = 0; TYPES && i < N_TYPES; i++) if (AT(TYPES, i * 0x48, u32) == type) return AT(TYPES, i * 0x48 + 0x24, i32);
    return 0;
}
/* The game tells its scripts something about an item's action: {prop, action, item, .., +18 1 = used}. A mark in the animation reports the use; with nothing in
 * his hand the action's end reports it once more (it notes the first report in the thing), and the script would take the price twice. It asks for the 1 and
 * does nothing else without it, so what comes above one report for each baggie goes on without it, for actions of one draw. */
void event(const u8 *ped, u32 phase, u8 *info) {
    struct trial *t = &S.t;
    if (ped != PLAYER || AT(info, 0x10, u32) != BAGGIE) return;
    const u8 *action = AT(info, 8, const u8 *);
    t->phases |= 1u << (phase & 31);
    if (phase != 2 || AT(info, 0x18, u32) != 1) return;
    t->draws = draws(action);
    if (t->at && t->used >= t->allowed && t->draws <= 1) { AT(info, 0x18, u32) = 0; t->held++; t->held_at = TIMER; return; }
    t->action = action ? AT(action, 8, u32) : 0;
    t->prop = AT(info, 0, u64) != 0;
    t->used_at = TIMER;
    t->used++;
}
/* what baggie.c calls */
static void effect_wanted(void) { if (!S.t.at || TIMER - S.t.at > 3000) began(waiting() ? waiting() : 1); }   /* the count went down: a use without a start */
static void effect_end(u32 why) { (void)why; S.t.at = S.t.was_at = 0; }
static void game_forget(void) {}
static void game_look(u32 ped, float hp) {
    struct trial *t = &S.t;
    float factor = own_factor(ped);
    if (!t->was_at || TIMER - t->was_at >= 1000) {               /* was[1]: 1 to 2 s old, from before a use that is noticed only now */
        t->was[1] = t->was_at ? t->was[0] : (struct vitals){ hp, factor };
        t->was[0] = (struct vitals){ hp, factor };
        t->was_at = TIMER;
    }
    if (hp < t->hp_low) t->hp_low = hp;
    if (factor < t->factor_low) t->factor_low = factor;
}
static int effect_due(void) { return 0; }
static u32 effect_step(u32 ped, u8 *health) {
    (void)ped; (void)health;
    if (S.t.hold != 1) return 0;
    S.t.hold = 2;                                                /* here the script thread is in none of its script's code */
    for (u64 from = CLOCK; S.t.hold == 2 && CLOCK - from < HOLD_TICKS;) __asm__ volatile("pause");
    S.t.hold = 0;
    return 0;
}
static void effect_natives(const u64 ped[2]) { (void)ped; }
