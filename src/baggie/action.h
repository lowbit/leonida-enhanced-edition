/* Part 3, not proven, only with BAGGIE_ACTION: the animation. action_wanted() = a baggie was used, action_step(ped) every
 * frame (1 = call action_natives without the script lock), action_forget(),
 * action_busy() = it runs, for up to 10 s: a cigarette's effect came 7 s after its use.
 * It asks the game to start the baggie's own action, the way the game's scripts do for every other item. The game picks the
 * action by the item's tag and checks the player's state itself: when it cannot, it does nothing. Not known: what happens when the
 * animation's files are not in this copy. If the game starts one for the baggie itself, this one stays out. */
GAME void start_action(struct call *);                           /* native (ped, what, 0) */
GAME void *held_item(u32 ped, u32 slot);                         /* the task that plays an item's action, 0 = none */
enum { ACTION_MS = 300, BUSY_MS = 10000, WATCH_MS = 20000 };
#define TAG_INTERACTION 0xC76BC07Du

static void action_forget(void) { S.a.waits = S.a.runs = 0; }
static int action_busy(void) { return S.a.runs && S.a.ran < BUSY_MS; }
static int action_due(void) { return S.a.waits && (i32)(TIMER - S.a.due) >= 0; }
static void action_wanted(void) {
    S.a.waits = 1;
    S.a.due = TIMER + ACTION_MS;
}
static void action_runs(void) { S.a.runs = 1; S.a.since = TIMER; }
/* a script (or this part) calls the native; script lock held afterwards, as in the game's own code */
void started(void *script_lock, const struct call *c) {
    lock(script_lock);
    const u32 *what = (i32)c->flags < 0 ? 0 : (const u32 *)c->args[2];
    if (!what || S.a.asking) return;
    if (what[0] == BAGGIE) { S.a.by_game++; S.a.waits = 0; action_runs(); }
    for (u32 i = 0; i < 24; i++) S.a.last[i] = what[i];          /* for the log: how a script asks */
    S.a.others++;
}
static u32 action_step(u32 ped) {
    if (S.a.runs) {
        S.a.ran = TIMER - S.a.since;
        if (!held_item(ped, 0) || S.a.ran > WATCH_MS) S.a.runs = 0;
    }
    if (!action_due()) return 0;
    S.a.waits = 0;
    const u8 *item = item_record();
    for (u32 i = 0; item && i < AT(item, 0x40, u16); i++)
        if (AT(item, 0x38, const u32 *)[2 * i + 1] == TAG_INTERACTION) S.a.tag = AT(item, 0x38, const u32 *)[2 * i];
    return S.a.asking = S.a.tag != 0;
}
static void action_natives(const u64 ped[2]) {
    if (!S.a.asking) return;
    u32 what[32] = { BAGGIE, 0, ~0u, S.a.tag };                  /* item, action (0 = by the tag), prop (none), tag; the rest 0 */
    u64 args[4] = { ped[0], ped[1], (u64)what, 0 }, ret[2] = { 0 };
    start_action(&(struct call){ args, ret, 0 });
    S.a.asking = 0;
    if (ret[0]) { S.a.started++; action_runs(); } else S.a.refused++;
}
