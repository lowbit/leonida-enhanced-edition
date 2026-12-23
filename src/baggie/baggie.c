/* Uncensored: a used Coke Baggie works again. In the AU/NZ copy the game's script takes the baggie out of the inventory and
 * does nothing else. A workaround in parts that know nothing of each other, each to be replaced by the real thing alone:
 *   notice.h   the player used a baggie
 *   effect.h   gives what the item's data say, and takes it back
 * With BAGGIE_REAL (../leonida.h) real.h stands in place of effect.h: the game itself is brought to give it. Not seen on a console yet.
 * Hooks (stub.asm): the lock call of native IS_PED_DEAD_OR_DYING (tick: script thread); for effect.h the stamina function (drain) and
 * the lock call of the native that sets an entity's health (health_set: scripts).
 */
#ifndef BAGGIE_REAL
#define BAGGIE_REAL 0
#endif
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
typedef int i32; typedef long long i64;
#define GAME extern __attribute__((visibility("hidden")))
#define AT(p, off, type) (*(type *)((u8 *)(p) + (off)))
#define BAGGIE 0x86C4F67Du                                       /* the item */

struct call { const u64 *args; u64 *ret; u32 flags; };           /* how a script calls a native */
GAME void lock(void *), unlock(void *);
GAME void handle_of(u8 *ped, u64 handle[2], u32 kind);           /* the handle scripts know a ped by */
GAME u8 *health_of(u32 ped), *factor_of(u32 ped);
GAME u8 *PLAYER;                                                 /* the player's ped */
GAME u32 TIMER, UI_FLAGS;                                        /* TIMER: game time in ms */
#if BAGGIE_REAL
GAME u8 *TYPES; GAME u16 N_TYPES;                                /* the types of the items' actions: 0x48 bytes each, +0 name, +0x24 how often one use is reported */
#endif
#ifndef CLOCK                                                    /* the host test has its own */
#define CLOCK clock_ticks()
static u64 clock_ticks(void) { u32 lo, hi; __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi)); return (u64)hi << 32 | lo; }
#endif

struct notice {
    u64 ticks;                                                   /* +00 processor's clock at the last frame */
    i32 count;                                                   /* +08 baggies at the last look, -1 = not known */
    u32 wheel, wheel_at;                                         /* +0C a wheel is or was just open; TIMER then */
    u32 uses, gone;                                              /* +14 for the log; gone = taken out without a wheel */
};
struct effect {
    volatile u32 until;                                          /* +00 TIMER at which it ends, 0 = none */
    u32 ms;                                                      /* +04 how long it lasts */
    float drain;                                                 /* +08 our drain factor */
    u32 due, waits;                                              /* +0C TIMER at which a noticed use gets its effect; 1 = one waits */
    u32 bar;                                                     /* +14 the bar's look is from here */
    u32 points, ask;                                             /* +18 natives to call: health to set; 1 + the bar's look; 0 = no */
    /* for the log */
    u32 given, by_game, unread, ended, why;                      /* +20 .. +30 by_game, unread: uses we left alone */
    float before, by_game_to, after;                             /* +34 the game's own drain factor at the use, what it made of it, at the end */
    float refill, health, stamina, stamina_full, hp, hp_after;   /* +40 the records' first two values, then the player's */
    float wanted, lost;                                          /* +58 points the game wanted to take, and took */
    float stamina_after;                                         /* +60 read a frame after the refill, as hp_after */
    u32 look;                                                    /* +64 1 = read them now */
};
struct doubt {                                                   /* of notice.h */
    i32 before, after;                                           /* +00 baggies before a break, -1 = none; after the last use */
    u32 unseen, back;                                            /* +08 for the log: gone in a break; uses that were none, the count was up again */
};
struct own {                                                     /* of effect.h: what the game does itself */
    float own;                                                   /* +00 its drain factor at the last frame, 0 = not known */
    u32 at, untold;                                              /* +04 TIMER when it last gave an effect; 1 = no use of a baggie is known for that yet */
    u32 use_at;                                                  /* +0C TIMER of the last use that has not got ours */
    u32 owing;                                                   /* +10 baggies we took the price for and its script did not */
    float paid[8];                                               /* +14 their prices, the last one last */
    u32 took_at, took, fresh, given_back;                        /* +34 TIMER of its last price; prices for one use; 1 = one is for the baggie used now; ours given back */
    u32 asking;                                                  /* +44 the call is our own */
    float was, back, left;                                       /* +48 for the log: health before, points given back, health after */
};
#if BAGGIE_REAL
struct vitals { float hp, factor; };                             /* the player's health, the game's drain factor */
struct trial {                                                   /* of real.h */
    volatile u32 key, hold;                                      /* +00 from the payload: the key put in for the baggie's own, 0 = none; 1 = stand still, 2 = it does */
    const struct call *open;                                     /* +08 the native that runs, asked for a baggie */
    u32 start, asks, can, starts, started, put;                  /* +10 it is the one that starts; for the log: how often asked and the last answer, of both; the key of the last start */
    u32 at, used_at, used, phases, action, prop;                 /* +28 TIMER at the use and at its event; events with an effect; a bit for each kind of event; of the event: the action, 1 = a thing in his hand */
    float hp, hp_low, factor_low;                                /* +40 health before, the lowest since; the factor before is S.e.before */
    u32 was_at; struct vitals was[2];                            /* +4C both a second ago and two */
    i32 draws; u32 held, held_at, allowed;                       /* +60 how often the game reports one use of this action; reports kept from the script, TIMER at the last; how many may go to it */
    u32 what[0x18];                                              /* +70 the struct for the native */
};
#endif
struct state {
    u32 frames, frame, ped, owed_at;                             /* frame = TIMER at the last one; owed_at: of effect.h, when we last took a price */
    struct notice n;
    struct effect e;
    u8 *inventory;                                               /* of the ped at the last frame, 0 = none: the payload counts in it too */
    struct doubt d;
    struct own g;
#if BAGGIE_REAL
    _Alignas(16) struct trial t;
#endif
};
_Static_assert(__builtin_offsetof(struct state, n) == 0x10 && sizeof(struct notice) == 0x20 && sizeof(struct effect) == 0x68 &&
               sizeof(struct state) == (BAGGIE_REAL ? 0x1E0 : 0x108), "../baggie.h struct bg_state reads this");
#if BAGGIE_REAL
_Static_assert(__builtin_offsetof(struct state, t) == 0x110 && __builtin_offsetof(struct state, t.what) == 0x180, "the same");
#endif
GAME struct state S;

static u8 *health_points(u32 ped) { u8 *part = health_of(ped); return part ? AT(AT(part, 0x20, u8 *), 0x68, u8 *) : 0; }

static float own_factor(u32 ped) { u8 *c = factor_of(ped); return c ? AT(c, 0x38, float) : 1.0f; }   /* the game's */

#include "notice.h"
#if BAGGIE_REAL
#include "real.h"
#else
#include "effect.h"
#endif

static u32 step(void) {                                          /* once a frame, script lock held; 1 = natives to call */
    u8 *ped = PLAYER;
    u32 id = ped ? AT(ped, 0x9C, u32) : 0;
    S.frames++;
    if (id != S.ped) { effect_end(OTHER_PED); game_forget(); notice_forget(); S.d.before = -1; S.ped = id; }   /* a load, a respawn, the other character */
    u8 *health = id ? health_points(id) : 0;
    if (!health) return 0;
    float hp = AT(health, 0x50, float);
    if (hp < 1.0f) { effect_end(DIED); game_forget(); notice_forget(); S.d.before = -1; }
    else {
        game_look(id, hp);
        if (noticed(id)) effect_wanted();
    }
    if (effect_due() && !use_stands(id)) { S.d.back++; S.e.waits = 0; }
    return effect_step(id, health);
}
void tick(void *script_lock) {                                   /* instead of the native's lock call */
    lock(script_lock);
    if (TIMER == S.frame) return;
    S.frame = TIMER;
    if (!step()) return;
    u64 ped[2];
    handle_of(PLAYER, ped, 2);
    unlock(script_lock);                                         /* natives take it themselves */
    effect_natives(ped);
    lock(script_lock);
}
