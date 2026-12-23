/* Part 1: noticed(ped) = 1 when the player has just used a baggie, notice_forget() = nothing seen so far counts.
 * A use is the number of baggies going down by one while a wheel is open or was a moment ago, and everything went on without a
 * break: the wheel offers nothing but "Use" for it. A sale, a drop or a script that takes it has no wheel; a load, a pause and
 * another ped start a new count. The items page sets the flag of the weapon wheel (measured 2026-12-23: 4 while open, 0 after). */
GAME u8 *bag_of(u32 ped);
GAME i64 item_count(u8 *inventory, u32 item, u32 group);
/* The game counts in a group of slots (item database +0xB0), not in a slot: a slot's own id is no group and always counts 0. This group is
 * the slot of the smokes and drugs, 0xDFB35A06, in the bag of the character the inventory belongs to. Measured on 01.003.001 with the
 * game's function: 1 baggie gave 1, none 0, 40 cigarettes 40. 01.002.001 has the same table of 331 groups (read from it on 2026-12-05). */
#define SMOKES_AND_DRUGS 0x4EDDCF4Eu
enum { UI_WHEEL = 0x04, UI_PAUSE = 0x100 };
enum { AFTER_MS = 1500, LOOK_WHEEL = 4, LOOK_IDLE = 32 };        /* the looks are in frames */
#define BREAK_TICKS 1600000000ull                                /* about 1 s */

static void notice_forget(void) { S.n.count = -1; S.n.wheel = 0; }
static int noticed(u32 ped) {
    struct notice *n = &S.n;
    u64 ticks = CLOCK;
    u8 *bag = bag_of(ped), *inventory = bag ? AT(bag, 0x18, u8 *) : 0;
    if (ticks - n->ticks > BREAK_TICKS) notice_forget();
    n->ticks = ticks;
    S.inventory = inventory;
    if (!inventory || (UI_FLAGS & UI_PAUSE)) { notice_forget(); return 0; }
    if (UI_FLAGS & UI_WHEEL) {
        if (!n->wheel) n->count = -1;                            /* what went before it opened is no use */
        n->wheel = 1;
        n->wheel_at = TIMER;
    } else if (n->wheel && TIMER - n->wheel_at > AFTER_MS) n->wheel = 0;
    if (n->count >= 0 && S.frames % (n->wheel ? LOOK_WHEEL : LOOK_IDLE)) return 0;
    i32 count = (i32)item_count(inventory, BAGGIE, SMOKES_AND_DRUGS), less = n->count - count;
    int use = n->count > 0 && less == 1 && n->wheel;
    if (use) n->uses++;
    else if (n->count > 0 && less > 0) n->gone++;
    n->count = count;
    return use;
}
