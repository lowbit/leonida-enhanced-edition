/* Our own pictures in the game's UI: the payload's side of bagpic/bagpic.c, shared by Custom's picture in the radio wheel (radio_runtime.h) and those of the
   items (bagpic.h). Its code goes in once a game, for whoever needs it first; then the pictures are made, one after another. Included by radio_runtime.h,
   whose functions it uses for the textures. */
#ifndef LEONIDA_OWN_PIC_H
#define LEONIDA_OWN_PIC_H
#include "data_bagpic.h"

#define BP_MARK(i) (0x1000ull << (i))              /* picture i's own bit: the game's list of files does not look at bits 12 to 22 of a key */
#define BP_S    0xE81A000u
enum { BP_N = 3, PIC_CUSTOM = BP_N, PIC_N };    /* the items' (bagpic.h BP_OURS), Custom's */
struct bp_shown {                                  /* bagpic/bagpic.c struct shown */
    uint64_t image, ui, texture;
    uint32_t asked, handed, refused, a;
    uint64_t game[2], b;                           /* only the payload's: the game's own keys of the item's pictures, by BP_SIZES */
};
struct bp_state {                                  /* bagpic/bagpic.c struct state */
    uint32_t req, done;
    uint64_t real, manager;
    uint32_t runs, which;
    uint64_t custom, station, free[2];
    struct bp_shown item[PIC_N];
};
_Static_assert(offsetof(struct bp_state, item) == 0x40 && sizeof(struct bp_shown) == 0x40 && sizeof(struct bp_state) == 0x140, "bagpic.c struct state");
static struct {                                    /* the game this belongs to */
    pid_t pid; int in, which, step;                /* step: of the picture that is being made, 0 = none is */
    const char *not, *name; const uint8_t *rgba;   /* not: why its code is not in */
    unsigned failed;                               /* a bit for each picture */
} g_pic;

static int bp_rd(uint64_t a, void *v, size_t n) { return phys_rw(a, v, n, 0); }
static int bp_put(size_t off, const void *v, size_t n) { return phys_rw(g_base + BP_S + off, (void *)(uintptr_t)v, n, 1); }
#define BP_PUT(field, v) bp_put(offsetof(struct bp_state, field), &(v), sizeof(v))
#define BP_PUT_OF(i, field, v) bp_put(offsetof(struct bp_state, item) + (i) * sizeof(struct bp_shown) + offsetof(struct bp_shown, field), &(v), sizeof(v))
/* Puts its code into the game. NULL = it is in, else why not; the caller looks whether the game just closed */
static const char *pic_code(void) {
    if (g_pic.pid != g_pid) { memset(&g_pic, 0, sizeof g_pic); g_pic.pid = g_pid; }
    if (g_pic.in) return g_pic.not;
    int was = live_state(gBP, N_LINES(gBP));
    if (!was) lg_step("Our pictures: writing their code now");
    const char *not = was < 0 ? "other code is in its place, another mod's or another Leonida build's" : !was && live_write(gBP, N_LINES(gBP), 1) ? "its code could not be written" : NULL;
    g_pic.in = 1; g_pic.not = not;
    if (!not) lg_step(was ? "Our pictures: their code is still in" : "Our pictures: their code is in");
    return not;
}
/* image, its pixels, its texture, one more owner for that so that the game never frees it: each step once its answer is there */
static int pic_step(const struct bp_state *s) {
    static const uint32_t none = 0, make = 1, texture = 3;
    const struct bp_shown *t = &s->item[g_pic.which];
    uint32_t which = (uint32_t)g_pic.which; uint16_t owners; uint64_t manager, tex;
    switch (g_pic.step) {
    case 0:
        if (!(manager = ic_tm())) return 0;        /* the game's UI is not up yet */
        /* req first: ended half way, the next Leonida finds nothing asked, not something that never gets done */
        if (BP_PUT(req, none) || BP_PUT(manager, manager) || BP_PUT(which, which) || BP_PUT(done, none) || BP_PUT(req, make)) return -1;
        return 1;
    case 1:
        if (!s->done) return 0;
        return s->done == 1 && !ic_fill_with(g_pic.name, t->image, g_pic.rgba) && !BP_PUT(req, texture) ? 1 : -1;
    case 2:
        if (s->done != 3) return 0;
        if (!(tex = ic_check_tex_of(g_pic.name, t->image, t->ui)) || rc_rd(tex + 0x46, &owners, 2)) return -1;
        owners++;
        return rc_wr(tex + 0x46, &owners, 2) || BP_PUT_OF(which, texture, tex) ? -1 : 1;
    }
    return 0;
}
/* The next step of picture i, or of the one that is being made: whoever calls helps it on. s: the state as just read; rgba: 128x128, and it stays.
   1 = picture i is ready, 0 = not yet, -1 = the game made none. A Leonida before this one may have done some of it. */
static int pic_make(const struct bp_state *s, int i, const char *name, const uint8_t *rgba) {
    if (s->item[i].texture) return 1;
    if (g_pic.failed >> i & 1) return -1;
    if (!g_pic.step) {
        /* the Leonida before this one asked: the game is at it just now, or has not taken it yet and would make it for picture i */
        if (s->req == 2 ? !s->done : s->req == 4 ? s->done != 3 : s->req && s->which != (uint32_t)i) return 0;
        g_pic.which = i; g_pic.name = name; g_pic.rgba = rgba;
        if (s->req && s->which == (uint32_t)i) g_pic.step = s->req >= 3 ? 2 : 1;
    }
    int r = pic_step(s), mine = g_pic.which == i;
    if (r < 0) {
        if (own_gone(g_pid)) return 0;
        g_pic.failed |= 1u << g_pic.which; g_pic.step = 0;
        return mine ? -1 : 0;
    }
    if ((g_pic.step += r) < 3) return 0;
    g_pic.step = 0;
    return mine;
}
/* Is the file of a key in this copy? As the game finds it. 0 also when it is not to be read just now */
static int bp_file(uint64_t key) {
    static uint64_t part[4096];
    uint32_t i = key & 0xFFF; uint16_t n; uint8_t fast; uint64_t at, pack, keys, real;
    if (bp_rd(g_base + BP_FILES_FAST, &fast, 1) || !fast || bp_rd(g_base + BP_FILES_N + 2 * i, &n, 2) || !n || n > 4096 ||
        bp_rd(g_base + BP_FILES + 8 * i, &at, 8) || !at || bp_rd(at, part, 8u * n)) return 0;
    for (int k = 0; k < n; k++)
        if ((part[k] & 0x1FFFFFFFFFFull) == key >> 23)
            return bp_rd(g_base + BP_PACKS + 8 * (part[k] >> 41 & 0xFF), &pack, 8) || !pack || bp_rd(pack + 0x10, &keys, 8) || !keys ||
                   bp_rd(keys + 8 * (part[k] >> 49), &real, 8) || (real ^ key) & ~0x7FF000ull ? 0 : 1;
    return 0;
}
#endif
