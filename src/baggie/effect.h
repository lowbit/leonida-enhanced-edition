/* Part 2: effect_wanted(ped) = a baggie was used, effect_step(ped, health) every frame (1 = call effect_natives without the
 * script lock), effect_end(why),
 * effect_later() = not yet, begin the wait again. The numbers are those of the baggie's own effect records in the game's memory.
 *
 * It waits a second first, or until a second after the animation. When the game's own drain factor goes down in that time, or later while the effect runs, the game
 * gives one itself and this one stays out of the way. The slower drain writes nothing into the game: drain() stands in the game's stamina function and makes a
 * loss smaller while the time runs. It is game time, so it stands still in a pause and ends by itself, also when tick() is
 * not called any more or the payload is gone. A slower drain the game had before
 * (Adrenaline) is not added to. */
GAME u8 *factor_of(u32 ped), *stamina_of(u32 ped);
GAME void stamina_add(float points, u8 *stamina, u32 told);
GAME void set_health(struct call *), show_bar(struct call *);    /* natives */
GAME u8 BAR_ON;                                                  /* the stamina bar has the look of a boost */
enum { TIME_UP = 1, OTHER_PED, DIED, BY_GAME };                  /* why it ended */
enum { WAIT_MS = 1000 };

/* ==== GUESSED: what the records' numbers mean. Everything guessed about the effect is here and nowhere else.
 * drain: value 50 = the loss times 0.5. No boost of the game's own has been measured yet. To measure: use an Adrenaline (its
 *   records have the same two effects) and read the drain factor, component 0x25 +0x38, before and in the 30 s.
 * +0x10 of a record = seconds: three boosts of 2026-12-05 ended 30, 38 and 30 s after they began. */
static float drain_meant(float value) { return 1.0f - value / 100.0f; }
enum { MS_PER_UNIT = 1000 };
/* ==== end of the guesses */
/* health: value -25 = a quarter of the ped's full points, +0x48, the only maximum a script can ask for. Measured 2026-12-23 at 170 full
 * points: the wheel's preview for a baggie is a quarter of a bar that shows 170; a whole cigarette, the same -25, took 36 in 9 draws of 4, which
 * fits 42.5 / 9 cut to whole points. */
static float health_meant(float value, const u8 *health) { return AT(health, 0x48, float) * value / 100.0f; }
#define HEALTH_KEPT 50.0f                                        /* our own limit: below it the game counts a ped as wounded */

enum { STAMINA_REFILL = 0x657862A6, HEALTH_REFILL = 0x283BF6DD, SLOWER_DRAIN = 0x6791AA85 };   /* the types of an effect */
static int effect_read(void) {                                   /* 1 = the records are there and make sense */
    struct effect *e = &S.e;
    const u8 *item = item_record(), *all = item ? AT(DATABASE, 0x30, const u8 *) : 0;
    float value = 0, refill = 0, health = 0;
    i32 units = 0;
    for (u32 i = 0; item && i < AT(item, 0x60, u16); i++)
        for (u32 k = 0; k < AT(DATABASE, 0x38, u16); k++) {      /* {id, type, i32, f32 value, +10 time, .., ..} */
            const u8 *r = all + k * 0x1C;
            if (AT(r, 0, u32) != AT(item, 0x58, const u32 *)[i]) continue;
            if (AT(r, 4, u32) == STAMINA_REFILL) refill = AT(r, 0xC, float);
            if (AT(r, 4, u32) == HEALTH_REFILL) health = AT(r, 0xC, float);
            if (AT(r, 4, u32) == (u32)SLOWER_DRAIN) { value = AT(r, 0xC, float); units = AT(r, 0x10, i32); }
        }
    if (!(value > 0 && value < 100 && units > 0 && units <= 600 && refill >= 0 && refill <= 100 && health <= 0 && health >= -100)) return 0;
    e->drain = drain_meant(value);
    e->ms = (u32)units * MS_PER_UNIT;
    e->refill = refill;
    e->health = health;
    return 1;
}
static float own_factor(u32 ped) { u8 *c = factor_of(ped); return c ? AT(c, 0x38, float) : 1.0f; }   /* the game's */
static int running(void) { u32 until = S.e.until; i32 left = (i32)(until - TIMER); return until && left > 0 && left <= (i32)S.e.ms; }

float drain(float points, u8 *stamina) {                         /* the game changes a ped's stamina, below 0 = a loss; any thread */
    if (!(points < 0) || !running()) return points;
    u8 *ped = (u8 *)(AT(stamina, 8, u64) & ~15ull);
    if (!ped || AT(ped, 0x9C, u32) != S.ped) return points;
    if (-points >= AT(stamina, 0x68, float)) return points;      /* all that is left: the game never asks for more, and made smaller it would never be 0 */
    float own = own_factor(S.ped), less = own > S.e.drain ? points * (S.e.drain / own) : points;   /* own is in points already */
    S.e.wanted -= points;
    S.e.lost -= less;
    return less;
}
static void effect_wanted(u32 ped) {
    if (!S.e.waits) S.e.before = own_factor(ped);
    S.e.waits = 1;
    S.e.due = TIMER + WAIT_MS;
}
static void effect_later(void) { if (S.e.waits) S.e.due = TIMER + WAIT_MS; }
static int effect_due(void) { return S.e.waits && (i32)(TIMER - S.e.due) >= 0; }
static void effect_end(u32 why) {
    if (S.e.look) { S.e.look = 0; S.e.hp_after = S.e.stamina_after = -1; S.e.given++; }   /* another ped or dead now: not the effect's numbers */
    S.e.waits = 0;
    if (!S.e.until) return;
    S.e.until = 0;
    S.e.why = why;
    S.e.after = own_factor(S.ped);
    S.e.ended++;
}
static void effect_give(u32 ped, u8 *health) {
    struct effect *e = &S.e;
    if (!effect_read()) { e->unread++; return; }
    u8 *stamina = stamina_of(ped);
    if (stamina) {
        e->stamina = AT(stamina, 0x68, float);
        e->stamina_full = AT(stamina, 0x60, float);
        stamina_add(e->stamina_full * e->refill / 100.0f, stamina, 0);
    }
    float left = AT(health, 0x50, float) + health_meant(e->health, health);
    if (left < HEALTH_KEPT) left = HEALTH_KEPT;
    e->hp = AT(health, 0x50, float);
    if (left < e->hp) e->points = (u32)left;
    if (!e->until) e->wanted = e->lost = 0;
    u32 until = TIMER + e->ms;
    e->until = until ? until : 1;
    e->look = 1;
}
static u32 effect_step(u32 ped, u8 *health) {
    struct effect *e = &S.e;
    float own = own_factor(ped);
    if (e->look) {                                               /* a frame later: what the game made of it */
        u8 *stamina = stamina_of(ped);
        e->look = 0;
        e->stamina_after = stamina ? AT(stamina, 0x68, float) : 0;
        e->hp_after = AT(health, 0x50, float);
        e->given++;
    }
    if ((e->waits || e->until) && own < e->before) { e->by_game++; e->by_game_to = own; effect_end(BY_GAME); }
    if (effect_due()) { e->waits = 0; effect_give(ped, health); }
    if (e->until && !running()) effect_end(TIME_UP);
    if (e->until && !BAR_ON) { e->bar = 1; e->ask = 2; }         /* also when a boost of the game's own ends before this one */
    if (!e->until && e->bar) {
        e->bar = 0;
        if (BAR_ON && own >= 1.0f) e->ask = 1;                   /* else the look is the game's now */
    }
    return e->points || e->ask;
}
static void effect_natives(const u64 ped[2]) {
    struct effect *e = &S.e;
    u64 ret[2], health[7] = { ped[0], ped[1], e->points }, bar[3] = { 1, e->ask - 1, 0 };   /* (ped, points, by nobody, no damage), (stamina, on, 0) */
    if (e->points) set_health(&(struct call){ health, ret, 0 });
    if (e->ask) show_bar(&(struct call){ bar, ret, 0 });
    e->points = e->ask = 0;
}
