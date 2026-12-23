/* Uncensored, the Coke Baggie's picture: the payload's side of bagpic/bagpic.c. uncensored.h calls bagpic_tick once a second while the
   game shows the items; that call is all the option knows of it. Included by vipatch.c, after the radio's own picture, whose
   functions it uses for its texture. */
#ifndef LEONIDA_BAGPIC_H
#define LEONIDA_BAGPIC_H
#include "data_bagpic.h"
#include "bagpic_rgba.h"                           /* bagpic/baggie.rgba, drawn by bagpic/mk_picture.py */

/* Keys are the first 64 bits of murmur3 x64 128 over a file's name in lower case, so they are the same in every version.
   The baggie's is not known yet and no name we tried gives it: a build with BAGPIC_LEARN finds it (0 = the picture stays out).
   The other one must be a square picture of this copy that the wheel shows as large as the baggie should be. */
#define BP_KEY_BAGGIE 0ull
#define BP_KEY_OTHER  0ull
#define BP_OURS       0x1000ull                    /* the game's list of files does not look at this bit of a key, bagpic.c does */
#define BP_S          0xE81A000u
#define BP_SEEN       48
struct bp_state {                                  /* bagpic/bagpic.c struct state */
    uint32_t runs, req, done, swaps;
    uint64_t missing, instead, image, manager, ui, texture;
    uint32_t handed, refused, seen, learn;
    struct { uint64_t key, file; uint32_t name, size, known, times; } at[BP_SEEN];
};
_Static_assert(sizeof(struct bp_state) == 0x650, "bagpic.c struct state");
static struct { pid_t pid; int in, step, told; int64_t since; } g_bp;   /* the game this belongs to; in: 1 = its code is in, -1 = not possible (told); step 5 = ready */

static int bp_put(size_t off, const void *v, size_t n) { return phys_rw(g_base + BP_S + off, (void *)(uintptr_t)v, n, 1); }
#define BP_PUT(field, v) bp_put(offsetof(struct bp_state, field), &(v), sizeof(v))
static void bp_not(const char *why) {
    g_bp.in = -1;
    lg("Coke Baggie: no picture for it: %s", why);
    check_value("Coke Baggie picture", CHECK_WRONG, "%s", why);
}
#ifdef BAGPIC_LEARN
/* what the open wheel asks for, each once; the first picture that is not in this copy is taken for the baggie's, the first square one
   that is there for its stand-in. /data/leonida-ee/bagpic.txt with two keys in hex, "missing instead", decides otherwise. */
static void bp_learn(const struct bp_state *s, uint64_t *missing, uint64_t *instead) {
    for (int i = 0; i < BP_SEEN && i < (int)s->seen; i++) {
        uint32_t w = s->at[i].size & 0xffff, h = s->at[i].size >> 16;
        if (i >= g_bp.told) {
            lg("Coke Baggie picture, seen %d: key %016llx dictionary %016llx name %08x, %s %ux%u", i, (unsigned long long)s->at[i].key,
               (unsigned long long)s->at[i].file, s->at[i].name, s->at[i].known == 1 ? "in this copy" : s->at[i].known == 2 ? "NOT IN THIS COPY" : "by dictionary", w, h);
            g_bp.told = i + 1;
        }
        if (s->at[i].known == 2 && !*missing) *missing = s->at[i].key;
        if (s->at[i].known == 1 && !*instead && w == h && w >= 64 && w <= 512) *instead = s->at[i].key ^ BP_OURS;
    }
    FILE *f = fopen("/data/leonida-ee/bagpic.txt", "r");
    unsigned long long a, b;
    if (f) { if (fscanf(f, "%llx %llx", &a, &b) == 2) { *missing = a; *instead = b; } fclose(f); }
}
#endif
/* image, its pixels, its texture, one more owner for that so that the game never frees it: each step once its answer is there */
static int bp_step(struct bp_state *s) {
    static const uint32_t make = 1, texture = 3;
    uint16_t owners;
    switch (g_bp.step) {
    case 0:
        if (!(s->manager = ic_tm())) return 0;     /* the game's UI is not up yet */
        if (BP_PUT(manager, s->manager) || BP_PUT(req, make)) return -1;
        return 1;
    case 1:
        if (!s->done) return 0;
        return s->done == 1 && !ic_fill_with("Coke Baggie picture", s->image, BAGPIC_RGBA) && !BP_PUT(req, texture) ? 1 : -1;
    case 2:
        if (s->done != 3) return 0;
        if (!(s->texture = ic_check_tex_of("Coke Baggie picture", s->image, s->ui)) || rc_rd(s->texture + 0x46, &owners, 2)) return -1;
        owners++;
        return rc_wr(s->texture + 0x46, &owners, 2) || BP_PUT(texture, s->texture) ? -1 : 1;
    }
    return 0;
}
static void bagpic_tick(void) {
    static struct bp_state s;
    uint64_t missing = BP_KEY_BAGGIE, instead = BP_KEY_OTHER ^ BP_OURS;
#ifdef BAGPIC_LEARN
    static const uint32_t learn = 1;
    instead = 0;
#else
    if (!missing) return;
#endif
    if (g_bp.pid != g_pid) { memset(&g_bp, 0, sizeof g_bp); g_bp.pid = g_pid; }
    if (g_bp.in < 0 || !g_own) return;             /* no memory block: baggie.h tells */
    if (!g_bp.in) {
        int was = live_state(gBP, N_LINES(gBP));
        if (!was) lg_step("Coke Baggie: writing its picture's code now");
        if (was < 0 || (!was && live_write(gBP, N_LINES(gBP), 1))) { bp_not(was < 0 ? "other code is in its place, another mod's or another Leonida build's" : "it could not be written"); return; }
        g_bp.in = 1;
        lg_step(was ? "Coke Baggie: its picture's code is still in" : "Coke Baggie: its picture's code is in");
    }
    if (phys_rw(g_base + BP_S, &s, sizeof s, 0)) return;
    if (g_bp.step < 3) {                           /* a Leonida before this one may have done some of it */
        if (!g_bp.step && s.texture) g_bp.step = 3;
        else if (!g_bp.step && s.req) g_bp.step = s.req >= 3 ? 2 : 1;
        int r = bp_step(&s);
        if (r < 0) { bp_not("the game made no texture for it"); return; }
        g_bp.step += r;
    }
#ifdef BAGPIC_LEARN
    if (!s.learn) BP_PUT(learn, learn);
    bp_learn(&s, &missing, &instead);
#endif
    if (g_bp.step == 3 && missing && instead && (s.missing != missing || s.instead != instead)) {
        if (BP_PUT(missing, missing) || BP_PUT(instead, instead)) return;
        lg("Coke Baggie: its picture is ready, key %016llx, in the place of %016llx", (unsigned long long)missing, (unsigned long long)instead);
    }
    check_ran("Coke Baggie picture", s.runs);
    check_value("Coke Baggie picture", s.refused ? CHECK_WRONG : g_bp.step == 3 && missing ? CHECK_OK : CHECK_WAITS, "step %d, put in %u times, shown %u times, refused %u times", g_bp.step, s.swaps, s.handed, s.refused);
}
#endif
