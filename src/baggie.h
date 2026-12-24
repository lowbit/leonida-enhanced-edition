/* Uncensored: a used Coke Baggie works again. The payload's side of baggie/baggie.c: it puts the code in and tells in the log what became of each baggie.
   uncensored.h calls baggie_tick once a second while the game shows the items. Included by vipatch.c. */
#ifndef LEONIDA_BAGGIE_H
#define LEONIDA_BAGGIE_H
#include "data_baggie.h"

#define BG_KEY 0x995F2F8Du                         /* whose animation he plays: pills. Adrenaline is 0x515B8AA4; nothing else changes with it */
#define BG_S 0xE817000u
struct bg_state { uint32_t key, started, reported, held, at, open; uint64_t answer; uint32_t what; };   /* baggie/baggie.c struct state, its beginning; what: the baggie's number from the first question on */
static struct { pid_t pid; int in; struct bg_state s; } g_bg;  /* the game this belongs to; 1 = in, -1 = not possible (told); as last read */

static void bg_not(const char *why) {
    if (own_gone(g_pid)) return;                   /* no fault: the game closed */
    g_bg.in = -1;
    lg("Coke Baggie: its code is not in: %s", why);
    check_value("Coke Baggie", CHECK_WRONG, "its code is not in: %s", why);
}
static void baggie_tick(void) {
    uint32_t key = BG_KEY;
    struct bg_state s;
    if (g_bg.pid != g_pid) { memset(&g_bg, 0, sizeof g_bg); g_bg.pid = g_pid; }
    if (g_bg.in < 0) return;
    if (!g_own) {
        if (g_own_pending) check_value("Coke Baggie", CHECK_WAITS, "its memory block is not made yet");
        else bg_not("its memory block could not be made. A used baggie does nothing");
        return;
    }
    if (!g_bg.in) {
        int was = live_state(gBG, N_LINES(gBG));
        if (!was) lg_step("Coke Baggie: writing its code now");
        if (was < 0) { bg_not("another Leonida build's code is in this game, or another mod's. Start the game again"); return; }
        if (own_gone(g_pid) || phys_rw(g_base + BG_S, &key, sizeof key, 1) || (!was && live_write(gBG, N_LINES(gBG), 1))) { bg_not("it could not be written. A used baggie does nothing"); return; }
        g_bg.in = 1;
        lg_step(was ? "Coke Baggie: its code is still in" : "Coke Baggie: its code is in");
        if (was) phys_rw(g_base + BG_S, &g_bg.s, sizeof g_bg.s, 0);   /* told by the Leonida before this one */
    }
    if (phys_rw(g_base + BG_S, &s, sizeof s, 0)) return;
    if (s.started != g_bg.s.started || s.reported != g_bg.s.reported || s.held != g_bg.s.held)
        lg("Coke Baggie: %u used, the game reported %u to its script, %u second reports kept from it", s.started, s.reported, s.held);
    check_value("Coke Baggie", CHECK_OK, "%u used, %u reported, %u second reports kept back, the game asked if he may: %s", s.started, s.reported, s.held, s.what ? "yes" : "no");
    g_bg.s = s;
}
#endif
