/* Uncensored, the workaround for the Coke Baggie: the payload's side of baggie/baggie.c. uncensored.h calls baggie_tick once a second
   while the game shows the items; that call is all the option knows of it. Included by vipatch.c. */
#ifndef LEONIDA_BAGGIE_H
#define LEONIDA_BAGGIE_H
#include "data_baggie.h"

#define BG_S 0xE817000u
struct bg_state {                                  /* baggie/baggie.c struct state */
    uint32_t frames, frame, ped, unused;
    uint64_t ticks; int32_t count; uint32_t wheel, wheel_at, uses, gone, unused2;
    uint32_t until, ms; float drain; uint32_t due, waits, bar, points, ask;
    uint32_t given, by_game, unread, ended, why;
    float before, by_game_to, after, refill, health, stamina, stamina_full, hp, hp_after, wanted, lost;
};
_Static_assert(offsetof(struct bg_state, until) == 0x30 && offsetof(struct bg_state, given) == 0x50 && sizeof(struct bg_state) == 0x90, "baggie.c struct state");
static const char *const BG_WHY[] = { "?", "the time is up", "another character, a respawn or a loaded save", "the player died", "the game gives one itself" };
static struct { pid_t pid; int in; struct bg_state s; } g_bg;   /* the game this belongs to; 1 = in, -1 = not possible; as last read */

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
static void baggie_tick(void) {
    struct bg_state s;
    if (!g_own) return;
    if (g_bg.pid != g_pid) { memset(&g_bg, 0, sizeof g_bg); g_bg.pid = g_pid; }
    if (g_bg.in < 0) return;
    if (!g_bg.in) {
        int was = live_state(gBG, N_LINES(gBG));
        g_bg.in = was == 1 || (!was && !live_write(gBG, N_LINES(gBG), 1)) ? 1 : -1;
        lg("Coke Baggie: %s", g_bg.in < 0 ? "its code is not in: another mod's in its place, or it could not be written. A used baggie does nothing" :
                              was == 1 ? "its code is still in" : "its code is in");
        if (g_bg.in < 0) { check_value("Coke Baggie", CHECK_WRONG, "its code is not in, a used baggie does nothing"); return; }
        if (was == 1) phys_rw(g_base + BG_S, &g_bg.s, sizeof g_bg.s, 0);   /* told by the Leonida before this one */
    }
    if (phys_rw(g_base + BG_S, &s, sizeof s, 0)) return;
    check_ran("Coke Baggie", s.frames);
    check_value("Coke Baggie", CHECK_OK, "%u used, %u effects given, %u by the game itself, %u without a wheel", s.uses, s.given, s.by_game, s.gone);
    bg_log(&s, &g_bg.s);
    g_bg.s = s;
}
#endif
