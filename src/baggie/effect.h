/* Part 2: effect_wanted(ped) = a baggie was used, effect_step(ped, health) every frame (1 = call effect_natives without the
 * script lock), effect_end(why). The numbers are those of the baggie's own effect records in the game's memory.
 *
 * It waits a second first. When the game gives an effect itself in that time, or later while this one runs, this one stays
 * out of the way (the game's own, below). The slower drain writes nothing into the game: drain() stands in the game's stamina function and makes a
 * loss smaller while the time runs. It is game time, so it stands still in a pause and ends by itself, also when tick() is
 * not called any more or the payload is gone. A slower drain the game had before
 * (Adrenaline) is not added to. */
GAME u8 *stamina_of(u32 ped);
GAME void stamina_add(float points, u8 *stamina, u32 told);
GAME void set_health(struct call *), show_bar(struct call *);    /* natives */
GAME u8 *entity_of(const u64 handle[2]);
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

GAME u8 *DATABASE;                                               /* the game's items and their effects */
static const u8 *item_record(void) {                             /* the baggie in it, 0 = not there */
    if (!DATABASE) return 0;
    const u8 *at = AT(DATABASE, 0x58, const u8 *);               /* sorted by item, 0x68 bytes each */
    u32 lo = 0, hi = AT(DATABASE, 0x60, u16);
    while (lo < hi) {
        u32 mid = (lo + hi) / 2;
        if (AT(at + mid * 0x68, 0, u32) < BAGGIE) lo = mid + 1; else hi = mid;
    }
    return lo < AT(DATABASE, 0x60, u16) && AT(at + lo * 0x68, 0, u32) == BAGGIE ? at + lo * 0x68 : 0;
}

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
static int running(void) { u32 until = S.e.until; i32 left = (i32)(until - TIMER); return until && left > 0 && left <= (i32)S.e.ms; }

float drain(float points, u8 *stamina) {                         /* the game changes a ped's stamina, below 0 = a loss; any thread */
    if (!(points < 0) || !running()) return points;
    u8 *ped = (u8 *)(AT(stamina, 8, u64) & ~15ull);
    if (!ped || AT(ped, 0x9C, u32) != S.ped) return points;
    if (points + AT(stamina, 0x68, float) <= 0) return points;  /* all that is left: the game never asks for more, and made smaller it would never be 0 */
    float own = own_factor(S.ped), less = own > S.e.drain ? points * (S.e.drain / own) : points;   /* own is in points already */
    S.e.wanted -= points;
    S.e.lost -= less;
    return less;
}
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

/* The game's own. Its script holds a baggie used alone back; at a second one 15 or 21 s later it gave the effect of both and took the price of both (measured
 * 2026-12-23: 117 to 33 points, factor 1 to 0.5, all within 0.7 s of the Cross), and the first had been paid to us. Two signs: the drain factor goes down, and
 * the script lowers the player's health by a whole price, with the native that all 13 uses of an item in the trace of 2026-12-05 called. Its lock call goes to
 * health_set: there our price goes back into what the script asks for, before the game sees it. So by our doing the player is not even for a moment lower than by
 * the game's rules alone. */
enum { BATCH_MS = 2000 };                                        /* what the script does for one use comes within this */
enum { OWED_MS = 60000 };                                        /* its script lets a kept baggie go in this time or never: after 21 s it did, after 65 s and more not (measured) */
enum { LATE_MS = 500 };                                          /* a use is seen this long after the game gave its effect at most */
static int recent(u32 at) { return at && TIMER - at < BATCH_MS; }
static void game_gives(void) {
    int more = recent(S.g.at);                                   /* the other sign of the same */
    S.g.at = TIMER;
    if (S.e.waits || S.e.until) { S.e.by_game++; effect_end(BY_GAME); }
    else if (!more) S.g.untold = 1;
}
static void game_look(u32 ped, float hp) {                       /* every frame */
    (void)hp;
    float own = own_factor(ped);
    if (own < S.g.own) { S.e.before = S.g.own; S.e.by_game_to = own; game_gives(); }
    S.g.own = own;
}
static void game_forget(void) { S.g.own = 0; S.g.untold = S.g.owing = 0; }   /* another ped */
static void effect_wanted(void) {
    S.g.use_at = TIMER;
    if (S.g.at && TIMER - S.g.at < LATE_MS) { S.e.by_game += S.g.untold; S.g.untold = 0; return; }
    S.e.before = S.g.own;
    S.e.waits = 1;
    S.e.due = TIMER + WAIT_MS;
}
static void owe(float points) {                                  /* the script may still take the price of this baggie itself */
    S.g.paid[S.g.owing++ % 8] = points;
    S.owed_at = TIMER;
    S.g.use_at = 0;
}
void health_set(void *script_lock, struct call *c) {             /* a script, or we, set the health of an entity: {handle, points, ..} */
    struct own *g = &S.g;
    u64 *args = (u64 *)c->args;
    lock(script_lock);
    if (g->asking || !(S.n.wheel || S.e.waits || running() || recent(g->took_at))) return;
    u8 *ped = args[0] ? entity_of(args) : 0;
    if (!ped || ped != PLAYER || AT(ped, 0x9C, u32) != S.ped || !effect_read()) return;
    u8 *inventory = inventory_of(S.ped), *health = health_points(S.ped);
    if (!health || !(u32)args[2]) return;                        /* 0: a script wants him dead. That goes through whatever is owed */
    float now = AT(health, 0x50, float), price = 0 - health_meant(S.e.health, health), asked = (float)(i32)args[2], to = asked, back = 0;
    if (!(price > 1) || !(asked < now)) return;                  /* a heal is no price, however big */
    if (TIMER - S.owed_at > OWED_MS) g->owing = 0;
    if (!recent(g->took_at)) g->took = g->given_back = g->fresh = 0;
    if (S.e.waits || recent(g->use_at) || (inventory && baggies(inventory) < S.n.count)) g->fresh = 1;   /* one price is for the baggie used just now: not paid yet */
    if (g->fresh && asked <= 1 && now - asked < price) to = now - price;   /* the script stops at the last point */
    i32 many = (i32)((now - to) / price + 0.5f);                 /* prices, each cut to whole points: 42 or 43 for 42.5. A draw of a cigarette is 4 */
    float rest = (now - to) / (float)many - price;
    if (many < 1 || (u32)many > g->owing + (g->fresh || g->took) || rest * rest > 1.5f * 1.5f) return;   /* more prices than baggies: something else */
    if (!g->took) { g->was = now; g->back = 0; }
    g->took_at = TIMER;
    g->took += (u32)many;
    while (g->owing && g->given_back + g->fresh < g->took) { back += g->paid[--g->owing % 8]; g->given_back++; }
    float room = AT(health, 0x48, float) - g->was - g->back;     /* without our price he would have had no more than full before it */
    if (back > room) back = room;
    if (back > 0) {
        g->back += back;
        to += back;
        if (to < 0 && asked < 0) to = now + back;                /* less than nothing is not done by the game: the health stays as it is */
        if (to > asked) args[2] = (u64)(i64)to;
    }
    g->left = (i32)args[2] < 0 ? now : (float)(i32)args[2];
    if (!g->fresh) return;
    if (!recent(g->at)) S.e.before = S.e.by_game_to = g->own;
    game_gives();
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
    owe(e->points ? e->hp - (float)e->points : 0);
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
    if (effect_due()) { e->waits = 0; effect_give(ped, health); }
    if (e->until && !running()) effect_end(TIME_UP);
    if (e->until && !BAR_ON) { e->bar = 1; e->ask = 2; }         /* also when a boost of the game's own ends before this one */
    if (!e->until && e->bar && !recent(S.g.at)) {                /* what the game gives comes with its look, before or after the rest of it */
        e->bar = 0;
        if (BAR_ON && own >= 1.0f) e->ask = 1;                   /* else the look is the game's now */
    }
    return e->points || e->ask;
}
static void effect_natives(const u64 ped[2]) {
    struct effect *e = &S.e;
    u64 ret[2], health[7] = { ped[0], ped[1], e->points }, bar[3] = { 1, e->ask - 1, 0 };   /* (ped, points, by nobody, no damage), (stamina, on, 0) */
    S.g.asking = 1;
    if (e->points) set_health(&(struct call){ health, ret, 0 });
    S.g.asking = 0;
    if (e->ask) show_bar(&(struct call){ bar, ret, 0 });
    e->points = e->ask = 0;
}
