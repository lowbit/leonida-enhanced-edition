/* Uncensored, the workaround for the Coke Baggie: the payload's side of baggie/baggie.c. uncensored.h calls baggie_tick once a second
   while the game shows the items; that call is all the option knows of it. Included by vipatch.c. */
#ifndef LEONIDA_BAGGIE_H
#define LEONIDA_BAGGIE_H
#include "data_baggie.h"

#if BAGGIE_ACTION
#include "data_baggie_anim.h"
#define BG_LINES gBGA, N_LINES(gBGA)
#else
#define BG_LINES gBG, N_LINES(gBG)
#endif
#define BG_S 0xE817000u
struct bg_state {                                  /* baggie/baggie.c struct state */
    uint32_t frames, frame, ped, unused;
    uint64_t ticks; int32_t count; uint32_t wheel, wheel_at, uses, gone, unused2;
    uint32_t until, ms; float drain; uint32_t due, waits, bar, points, ask;
    uint32_t given, by_game, unread, ended, why;
    float before, by_game_to, after, refill, health, stamina, stamina_full, hp, hp_after, wanted, lost;
#if BAGGIE_ACTION
    uint32_t action_due, action_waits, asking, tag, since, runs, started, refused, action_by_game, ran, others, last[24];
#endif
};
_Static_assert(offsetof(struct bg_state, until) == 0x30 && offsetof(struct bg_state, given) == 0x50 && sizeof(struct bg_state) == (BAGGIE_ACTION ? 0x120 : 0x90), "baggie.c struct state");
static const char *const BG_WHY[] = { "?", "the time is up", "another character, a respawn or a loaded save", "the player died", "the game gives one itself" };
static struct { pid_t pid; int in; struct bg_state s; } g_bg;   /* the game this belongs to; 1 = in, -1 = not possible (told); as last read */

static void bg_log(const struct bg_state *s, const struct bg_state *was) {
    if (s->uses != was->uses) lg("Coke Baggie: use %u noticed, %d left; the game's drain factor %.3f", s->uses, s->count, s->before);
    if (s->gone != was->gone) lg("Coke Baggie: %u taken out without a wheel (sold, dropped or by a mission), no effect", s->gone - was->gone);
    if (s->unread != was->unread) lg("Coke Baggie: NO EFFECT given, its records in the game's data are missing or not as expected");
    if (s->by_game != was->by_game) lg("Coke Baggie: the game changed the drain factor itself, %.3f to %.3f: a boost of its own, ours stays out", s->before, s->by_game_to);
    if (s->given != was->given) {
        float full = s->stamina + s->stamina_full * s->refill / 100;
        lg("Coke Baggie: effect %u given for %u s: stamina %.1f to %.1f of %.1f, drain factor %.3f instead of %.3f, health %.0f to %.0f (records: "
           "refill %.0f, health %.0f)", s->given, s->ms / 1000, s->stamina, full < s->stamina_full ? full : s->stamina_full, s->stamina_full,
           s->drain, s->before, s->hp, s->hp_after, s->refill, s->health);
    }
    if (s->ended != was->ended)
        lg("Coke Baggie: effect over (%s): stamina lost %.1f where the game took %.1f, drain factor in it %.3f; now the game's %.3f",
           BG_WHY[s->why < sizeof BG_WHY / sizeof BG_WHY[0] ? s->why : 0], s->lost, s->wanted, s->wanted > 0 ? s->lost / s->wanted : 1.0f, s->after);
}
#if BAGGIE_ACTION
static void bg_action_log(const struct bg_state *s, const struct bg_state *was) {
    char b[24 * 9 + 1]; int k = 0;
    if (s->others != was->others) {
        for (int i = 0; i < 24; i++) k += snprintf(b + k, sizeof b - (size_t)k, " %x", s->last[i]);
        lg("Coke Baggie: the game's script started the action of item %08x%s, asked with%s", s->last[0], s->action_by_game != was->action_by_game ?
           ", the baggie itself: ours stays out" : "", b);
    }
    if (s->refused != was->refused) lg("Coke Baggie: animation refused by the game (tag %08x)", s->tag);
    if (s->started != was->started) lg("Coke Baggie: animation started (tag %08x)", s->tag);
    if (!s->runs && (was->runs || s->started != was->started)) lg("Coke Baggie: animation %s after %u ms", s->ran > 20000 ? "STILL RUNNING" : "over", s->ran);
}
#endif
static void bg_not(const char *why) {
    g_bg.in = -1;
    lg("Coke Baggie: its code is not in: %s. A used baggie does nothing", why);
    check_value("Coke Baggie", CHECK_WRONG, "its code is not in: %s", why);
}
static void baggie_tick(void) {
    struct bg_state s;
    if (g_bg.pid != g_pid) { memset(&g_bg, 0, sizeof g_bg); g_bg.pid = g_pid; }
    if (g_bg.in < 0) return;
    if (!g_own) {
        if (g_own_pending) check_value("Coke Baggie", CHECK_WAITS, "its memory block is not made yet");
        else bg_not("its memory block could not be made");
        return;
    }
    if (!g_bg.in) {
        int was = live_state(BG_LINES);
        if (!was) lg_step("Coke Baggie: writing its code now");
        if (was < 0 || (!was && live_write(BG_LINES, 1))) { bg_not(was < 0 ? "other code is in its place, another mod's or another Leonida build's" : "it could not be written"); return; }
        g_bg.in = 1;
        lg_step(was ? "Coke Baggie: its code is still in" : "Coke Baggie: its code is in");
        if (was) phys_rw(g_base + BG_S, &g_bg.s, sizeof g_bg.s, 0);   /* told by the Leonida before this one */
    }
    if (phys_rw(g_base + BG_S, &s, sizeof s, 0)) return;
    check_ran("Coke Baggie", s.frames);
    if (!s.frames) check_value("Coke Baggie", CHECK_WRONG, "its code is in and never ran");
    else check_value("Coke Baggie", s.unread ? CHECK_WRONG : CHECK_OK, "%u used, %u effects given, %u by the game itself, %u without a wheel%s", s.uses,
                     s.given, s.by_game, s.gone, s.unread ? ", its records were missing or not as expected" : "");
    bg_log(&s, &g_bg.s);
#if BAGGIE_ACTION
    bg_action_log(&s, &g_bg.s);
#endif
    g_bg.s = s;
}
#endif
