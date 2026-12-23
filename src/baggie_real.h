/* Only with BAGGIE_REAL: the ways to the Coke Baggie's own effect, tried one after the other in one game. /data/leonida-ee/baggie.txt holds one word of
   BG_WAYS and is read once a second; without it the first one is used. The game's side is baggie/real.h. Included by baggie.h.
   When one way has been chosen on the console: a key stays as baggie/redirect.h with its two sites and that key, or the script as item_script.h with the hold
   of real.h; the rest of both real files goes. */
#ifndef LEONIDA_BAGGIE_REAL_H
#define LEONIDA_BAGGIE_REAL_H
#include "item_script.h"
#define BG_WAY_FILE DIR_ "/baggie.txt"
static const struct { const char *word, *what; uint32_t key; int script; } BG_WAYS[] = {
    { "adrenaline", "the animation of Adrenaline",                           0x515B8AA4, 0 },   /* first: its use was seen to be reported, three times out of three */
    { "pills",      "the animation of pills",                                0x995F2F8D, 0 },
    { "energy",     "the animation of an Energy Bar",                        0x208050A0, 0 },
    { "vape",       "the animation of a vape",                               0x731E643F, 0 },   /* several draws: last */
    { "own",        "the baggie's own animation, through our code",          0x51A934CE, 0 },
    { "script",     "no animation, the item script gives the effect at once", 0,          1 },
    { "none",       "nothing changed",                                       0,          0 },
};
#define BG_AT(field) (g_base + BG_S + offsetof(struct bg_state, field))
static struct { int way, told, wait, tries, can, closed; } g_br;   /* the way; 1 = its script part was told; seconds until the next search, and searches; the answer told; the use whose end was told */

static void bg_real_new_game(void) { memset(&g_br, 0, sizeof g_br); g_br.way = g_br.can = -1; g_is_at = 0; }
static int bg_way(void) {                          /* what the file asks for */
    char w[32] = "";
    FILE *f = fopen(BG_WAY_FILE, "r");
    if (!f) return 0;
    int n = fscanf(f, "%31s", w);
    fclose(f);
    for (int i = 0; n == 1 && i < (int)N_LINES(BG_WAYS); i++) if (!strcmp(w, BG_WAYS[i].word)) return i;
    return g_br.way < 0 ? 0 : g_br.way;            /* half written, or no word of ours */
}
static int bg_script(int on) {                     /* the item script changed or put back; 0 = done */
    uint32_t hold = 1, now = 0; int r = -1;
    if (own_gone(g_pid) || phys_rw(BG_AT(hold), &hold, 4, 1)) return -1;
    for (int i = 0; i < 100 && now != 2; i++) { usleep(1000); if (own_gone(g_pid) || phys_rw(BG_AT(hold), &now, 4, 0)) return -1; }   /* it closed meanwhile: never read through its page tables */
    if (now == 2 && !game_stop()) {
        if (!phys_rw(BG_AT(hold), &now, 4, 0) && now == 2) r = is_write(on);   /* it goes on by itself after 0.1 s: then nothing is written */
        hold = 0;
        if (!own_gone(g_pid)) phys_rw(BG_AT(hold), &hold, 4, 1);
        game_cont();
        return r;
    }
    hold = 0;
    if (!own_gone(g_pid)) phys_rw(BG_AT(hold), &hold, 4, 1);
    return r;
}
static void bg_script_tick(int want) {
    int is = is_now();
    if (is < 0) {                                  /* a new game, or the script was loaded again */
        if (g_br.wait) { g_br.wait--; return; }
        g_br.wait = g_br.tries++ < 5 ? 9 : 299;
        if (!is_find()) return;
        g_br.wait = 9; g_br.tries = 0;             /* for the next load */
        is = is_now();
    }
    if (is == want) { if (want && !g_br.told) { g_br.told = 1; lg("Coke Baggie: the item script is changed"); } return; }
    int r = bg_script(want);
    g_br.told = !r && want;
    lg("Coke Baggie: the item script %s", r ? "could not be changed now, tried again in a second" : want ? "is changed" : "is the game's again");
}
/* The drain factor alone could be Adrenaline's effect, whose animation is played: only the baggie also takes a quarter of the full health, 42 of Jason's 170. */
static const char *bg_verdict(const struct bg_state *s) {
    int factor = s->factor_low < s->before, health = s->hp_was - s->hp_low > 30;
    return factor && health ? "THE BAGGIE'S OWN EFFECT" : factor ? "only the drain factor, NOT the baggie's effect" : health ? "only health was lost, NOT the baggie's effect" : "no effect";
}
static void bg_real(const struct bg_state *s, const struct bg_state *was) {
    int way = bg_way();
    if (way != g_br.way) {
        uint32_t key = BG_WAYS[way].key;
        if (phys_rw(BG_AT(key), &key, 4, 1)) return;
        lg("Coke Baggie: the way is now \"%s\": %s", BG_WAYS[way].word, BG_WAYS[way].what);
        g_br.way = way;
    }
    bg_script_tick(BG_WAYS[way].script);
    if (proc_cr3(g_pid) != g_cr3) return;          /* it closed meanwhile */
    check_value("Coke Baggie, way", CHECK_OK, "%s; asked for a start %u times, item script %s", BG_WAYS[way].word, s->starts, is_now() == 1 ? "changed" : "as it was");
    if (s->asks != was->asks && (int)s->can != g_br.can) { g_br.can = (int)s->can; lg("Coke Baggie: may he use it now? The game says %s", s->can ? "yes" : "no"); }
    if (s->starts != was->starts) lg("Coke Baggie: start %u with the key %08x, the game says %s", s->starts, s->put, s->started ? "yes" : "no");
    if (!s->at) return;
    if (s->used && (s->used != was->used || s->at != was->at))
        lg("Coke Baggie: the game reports the use, %u ms after it began: action %08x in %d draws, %s in his hand, %u times so far", s->used_at - s->at, s->action, s->draws, s->prop ? "something" : "nothing", s->used);
    if (s->held && (s->held != was->held || s->at != was->at))
        lg("Coke Baggie: the game reports the same use AGAIN, %u ms after it began: kept from the script, or the player pays twice", s->held_at - s->at);
    uint32_t since = s->frame - s->at;
    if ((int)s->at == g_br.closed || since < (s->used ? s->used_at - s->at + 5000 : 15000)) return;
    g_br.closed = (int)s->at;
    lg("Coke Baggie: RESULT with \"%s\": use reported %u times of %u (%u more kept from the script, kinds %x), health %.1f to %.1f, drain factor %.3f to %.3f: %s", BG_WAYS[way].word, s->used, s->allowed, s->held, s->phases,
       s->hp_was, s->hp_low, s->before, s->factor_low, bg_verdict(s));
}
#endif
