/* Uncensored: a used Coke Baggie works again. In the AU/NZ copy the animation of the baggie is missing, so the game never gets to the moment at which it
 * tells its script that a baggie was used, and the script gives nothing. With another item's animation (redirect.h) it does, and everything a baggie
 * gives and costs is the game's own. When the game says that he cannot do it now, nothing starts and the baggie stays:
 * the script takes it only after the yes.
 * Hooks (stub.asm): the lock calls of the two natives, the jump to the unlock at the end of the one that starts the action, and the first call of the
 * function that reports a use to the scripts. Seen on the console on 01.003.001, with pills and with Adrenaline.
 */
typedef unsigned char u8; typedef unsigned int u32; typedef unsigned long long u64;
#define GAME extern __attribute__((visibility("hidden")))
#define AT(p, off, type) (*(type *)((u8 *)(p) + (off)))
#define BAGGIE 0x86C4F67Du                                       /* the item */
enum { RUNS_MS = 60000 };                                        /* an action without a report was still there after 21 s and gone after 65 (measured) */

struct call { const u64 *args; u64 *ret; u32 flags; };           /* how a script calls a native */
GAME void lock(void *), unlock(void *);
GAME u8 *PLAYER;                                                 /* the player's ped */
GAME u32 TIMER;                                                  /* game time in ms */
struct state {                                                   /* ../baggie.h struct bg_state */
    u32 key;                                                     /* +00 from the payload, before the hooks: whose animation */
    u32 started, reported, held;                                 /* +04 for the log: baggies started, uses told to the script, second reports kept from it */
    u32 at, open;                                                /* +10 TIMER at the last start; baggies started whose use is not reported yet */
    const u64 *answer;                                           /* +18 of the native that runs, 0 = not about a baggie */
    u32 what[0x18];                                              /* +20 the struct for the native */
};
_Static_assert(sizeof(struct state) == 0x80, "caves.map");
GAME struct state S;
#include "redirect.h"

void asked(void *script_lock, struct call *c) {                  /* instead of the lock call of both natives */
    lock(script_lock);
    S.answer = for_baggie(c) ? c->ret : 0;
    if (S.answer) with_key(c, S.what, S.key);
}
void started(void *script_lock) {                                /* instead of the unlock of the one that starts */
    if (S.answer && *S.answer) {
        S.open = TIMER - S.at < RUNS_MS ? S.open + 1 : 1;        /* a second baggie goes into the action of the first, and the game reports both */
        S.at = TIMER;
        S.started++;
    }
    unlock(script_lock);
}
/* The game tells its scripts something about an item's action: {prop, action, item, .., +18 1 = used}. The mark in the animation reports the use; some
 * animations (Adrenaline's, not the pills') report it once more at their end, and the script would take the price twice. It does nothing without the 1,
 * so what comes above one report for each baggie goes on without it. */
void event(const u8 *ped, u32 phase, u8 *info) {
    if (ped != PLAYER || phase != 2 || AT(info, 0x10, u32) != BAGGIE || AT(info, 0x18, u32) != 1) return;
    if (!S.open && TIMER - S.at < RUNS_MS) { AT(info, 0x18, u32) = 0; S.held++; return; }
    if (S.open) S.open--;
    S.reported++;
}
