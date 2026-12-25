/* Other mods' code in the eboot's free text tail. CheatRunner's cheats, ViceTuner and others pick the same gaps as
   our caves there and write without looking.
   - Before a write: a group whose cave holds neither the game's zeros nor our bytes is left out, and the player is told
     which feature that cost (cave_foreign, taken_note, taken_tell).
   - After it: a cheat switched on later can still write over a cave our hooks jump to. guard_tick looks once a second
     and takes those hooks out. A cave the game runs every frame can crash it before that look, so the caves known to
     collide are elsewhere (caves.map); nothing the payload does can stop the other write itself.
   Included by vipatch.c after the live code switches. */
#ifndef LEONIDA_CAVE_GUARD_H
#define LEONIDA_CAVE_GUARD_H
#include "data_code.h"

static int in_tail(uint32_t rva) { return rva >= TEXT_TAIL_LO && rva < TEXT_TAIL_HI; }
static int line_group_state(uint64_t base, const struct pline *l) {
    struct pgroup one = { "", 0, 1, l };
    return group_state(base, &one);
}
/* The Ultrawide cave holds the row's aspect in two places, 16:9 while the row is off. Any of the three is ours. */
static const uint32_t UW_ASP[3] = { 0x3FE38E39u, 0x40155555u, 0x40638E39u };   /* 16:9, 21:9 (2.333), 32:9 (3.556) */
static int uw_cave_state(uint64_t base) {
    uint8_t cur[76], ours[76], zero[76] = {0};
    if (phys_rw(base + UW_CAVE, cur, sizeof cur, 0)) return S_FAIL;
    if (!memcmp(cur, zero, sizeof cur)) return S_ORIG;
    line_new(base, &gW21[0], ours, sizeof ours);
    for (int i = 0; i < 3; i++) {
        memcpy(ours + 0x11, &UW_ASP[i], 4); memcpy(ours + 0x3F, &UW_ASP[i], 4);
        if (!memcmp(cur, ours, sizeof cur)) return S_DONE;
    }
    return S_MIXED;
}
static int tail_state(uint64_t base, const struct pline *l) {
    return l->rva == UW_CAVE ? uw_cave_state(base) : line_group_state(base, l);
}
/* The first of the group's text tail caves that another mod wrote to (neither zero nor ours), 0 = none. */
static uint32_t cave_foreign(uint64_t base, const struct pgroup *g) {
    for (int i = 0; i < g->n; i++)
        if (in_tail(g->l[i].rva) && tail_state(base, &g->l[i]) == S_MIXED) return g->l[i].rva;
    return 0;
}
/* Another mod changed one of the group's places in the game's own code: a byte there is neither the game's nor ours, and not zero, as code
   that is not in yet would be. Waiting does not bring such a group back. */
static int code_foreign(uint64_t base, const struct pgroup *g) {
    static uint8_t cur[2048], o[2048], nw[2048];
    for (int i = 0; i < g->n; i++) {
        const struct pline *l = &g->l[i];
        if (l->rva >= TEXT_TAIL_LO || line_group_state(base, l) != S_MIXED || phys_rw(base + l->rva, cur, l->n, 0)) continue;
        hexb(l->orig, o, sizeof o); line_new(base, l, nw, sizeof nw);
        for (uint32_t k = 0; k < l->n; k++) if (cur[k] && cur[k] != o[k] && cur[k] != nw[k]) return 1;
    }
    return 0;
}
/* A site whose bytes jump or call into the text tail. Every one can go back while the game runs: a thread still in the
   cave comes back behind the site, or behind a 5-byte call that was a 5-byte call before (checked by
   port/check_live.py). A site where that does not hold must not lead into the text tail: its code goes in the own
   block, which nothing needs to take out. */
static int site_to_tail(const struct pline *l) {
    uint8_t b[5];
    int32_t rel;
    if (in_tail(l->rva) || l->n < 5 || line_new(g_base, l, b, 5) != 5 || (b[0] != 0xE9 && b[0] != 0xE8)) return 0;
    memcpy(&rel, b + 1, 4);
    return in_tail(l->rva + 5 + (uint32_t)rel);
}

static char g_taken[160];         /* features left out for another mod's code, for one notification */
static void taken_note(const char *name) {
    size_t k = strlen(g_taken);
    snprintf(g_taken + k, sizeof g_taken - k, "%s%s", k ? ", " : "", name);
}
static void taken_tell(void) {
    if (!g_taken[0]) return;
    notify("%s: off this game. Another mod's code (a cheat?) is in their place. Restart GTA VI without it to get them.", g_taken);
    g_taken[0] = 0;
}

static unsigned long long g_guard_told;   /* groups the player was told about this game (one bit per GROUPS index) */
static void guard_group(int gi) {
    const struct pgroup *g = &GROUPS[gi];
    uint32_t lost = 0;
    int sites = 0, failed = 0;
    for (int i = 0; i < g->n && !lost; i++) {
        int s = in_tail(g->l[i].rva) ? tail_state(g_base, &g->l[i]) : S_DONE;
        if (s == S_ORIG || s == S_MIXED) lost = g->l[i].rva;
    }
    if (!lost) return;
    for (int i = 0; i < g->n; i++) sites += site_to_tail(&g->l[i]) && line_group_state(g_base, &g->l[i]) == S_DONE;
    if (!sites) return;                    /* nothing jumps there: a row switched it off, or it never went in */
    if (game_stop()) return;
    for (int i = g->n - 1; i >= 0; i--)
        if (site_to_tail(&g->l[i]) && line_group_state(g_base, &g->l[i]) == S_DONE && lines_write(&g->l[i], 1, 0)) failed = 1;
    game_cont();
    if (!failed && g->l == gNB && nb_force(0)) lg("No Bloom: its shared lines could not be taken out");
    int on = g_on[gi];
    if (!failed) g_on[gi] = 0;
    if (g_guard_told >> gi & 1) return;
    g_guard_told |= 1ull << gi;
    lg("%s: another mod wrote over its code at rva %x: %d hook(s) %s", g->name, lost, sites, failed ? "NOT taken out" : "taken out");
    if (on) notify("%s off: another mod (a cheat?) wrote over its code. Restart GTA VI to use it again.", g->name);
}
static void guard_tick(void) {
    int uw = 0;
    for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) {
        const struct pline *l = GROUPS[i].l;
        if (l == gW21 || l == gW32) uw |= g_on[i];
        if (g_on[i] && l != gHZ) guard_group(i);              /* 120 Hz hooks a GOT slot: hz_guard */
    }
    /* The Ultrawide row's Off leaves the aspect site on its cave, at 16:9. */
    for (int i = 0; !uw && i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (GROUPS[i].l == gW21) guard_group(i);
}
#endif
