/* Part 3, only with BAGGIE_ACTION: the player moves when a baggie is used. action_wanted() = a baggie was used, action_step(ped) every
 * frame (1 = call action_natives without the script lock), action_forget() = another ped, or dead: the game ended it with him.
 * The baggie's own actions want files that this copy most likely lacks, so another item's action is played with the baggie as its item:
 * the baggie has no model here, so his hand stays empty. It goes the way the game's scripts start every item: the game is asked whether
 * he can do that now (it knows water, falling, cover, a mission that moves him), then to start it. On foot only, and not while he
 * has another item in his hand. Refused in any way = only the effect, at its usual time.
 * It must never keep him: after `limit` ms the game is told to end it, as its scripts do; if it does not, none is started again. */
GAME void start_action(struct call *), can_start(struct call *), stop_action(struct call *), on_foot(struct call *);   /* natives */
GAME void *held_item(u32 ped, u32 slot);                         /* the task that plays an item's action, 0 = none */
enum { START = 1, STOP = 2, BEGIN_MS = 500, STOP_MS = 3000 };

static void action_forget(void) { S.a.wanted = S.a.runs = S.a.now = 0; }
static void action_wanted(void) { S.a.wanted = 1; }
static u32 action_step(u32 ped) {
    struct action *a = &S.a;
    if (a->runs) {
        a->ran = TIMER - a->since;
        if (!held_item(ped, 0) && a->ran > BEGIN_MS) a->runs = 0;   /* the task may come a frame after our call */
        else if (!a->stopped && a->ran > a->limit) { a->stopped = TIMER; a->stops++; a->asking = STOP; }
        else if (a->stopped && TIMER - a->stopped > STOP_MS) { a->runs = 0; a->stuck = 1; }
    }
    if (a->now | a->wanted) {
        a->now = a->wanted = 0;
        if (a->stuck || !a->item || held_item(ped, 0)) a->not_now++; else a->asking = START;
    }
    return a->asking != 0;
}
static u64 ask(void (*native)(struct call *), const u64 ped[2], const void *what) {
    u64 args[6] = { ped[0], ped[1], (u64)what }, ret[2] = { 0 };
    native(&(struct call){ args, ret, 0 });
    return ret[0];
}
static void action_natives(const u64 ped[2]) {
    struct action *a = &S.a;
    u32 what[32] = { a->item, a->action, ~0u, a->key };          /* item, action (0 = by the key), prop (none), key; the rest 0 */
    if (a->asking == STOP) ask(stop_action, ped, 0);
    else if (a->asking == START) {
        if (!ask(on_foot, ped, 0) || !ask(can_start, ped, what) || !ask(start_action, ped, what)) a->refused++;
        else { a->started++; a->runs = 1; a->stopped = 0; a->since = TIMER; S.e.due = TIMER + a->moment; }
    }
    a->asking = 0;
}
