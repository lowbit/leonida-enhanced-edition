/* Photo Studio rows: the payload's side of asm/photo_free.asm and asm/photo_focus.asm. Included by vipatch.c. */
#ifndef LEONIDA_PHOTO_STUDIO_H
#define LEONIDA_PHOTO_STUDIO_H

#define PF_BOX 0xE828400u
struct pf_box { uint32_t free, armed, prev, last; uint64_t cam; float held[3], way; uint32_t calls, turns; };   /* asm/photo_free.asm */
_Static_assert(sizeof(struct pf_box) == 0x30 && offsetof(struct pf_box, calls) == 0x28, "layout of asm/photo_free.asm");
#define PA_BOX 0xE828600u
struct pa_box { uint32_t last, frames; float start; uint32_t calls, ours; float metres; };   /* asm/photo_focus.asm */
_Static_assert(sizeof(struct pa_box) == 0x18 && offsetof(struct pa_box, calls) == 0xC, "layout of asm/photo_focus.asm");

static int pfr_get(void) { return g_own ? live_get("Photo Studio free camera") : -1; }
static int pfr_set(int v) { return live_set("Photo Studio free camera", v); }
/* Once a second, for the log: each time R3 switched. Reads only. */
static void pf_tick(void) {
    static uint32_t turns;
    int i = cfg_index("Photo Studio free camera");
    struct pf_box b;
    if (!g_own || i < 0 || !g_on[i] || phys_rw(g_base + PF_BOX, &b, sizeof b, 0) || b.turns == turns) return;
    turns = b.turns;
    lg("Photo Studio free camera: now %s (switched %u times, %u frames in Photo Studio)", b.free ? "free" : "round the character", b.turns, b.calls);
}

static int par_get(void) { return g_own ? live_get("Photo Studio autofocus") : -1; }
static int par_set(int v) { return live_set("Photo Studio autofocus", v); }
/* Once a second, for the log: when the focus went from the character to the slider or back. Reads only. */
static void pa_tick(void) {
    static uint32_t calls, ours; static int was;
    int i = cfg_index("Photo Studio autofocus");
    struct pa_box b;
    if (!g_own || i < 0 || !g_on[i] || phys_rw(g_base + PA_BOX, &b, sizeof b, 0) || b.calls == calls) return;
    int now = b.ours != ours ? 1 : 2;
    calls = b.calls; ours = b.ours;
    if (now != was) lg("Photo Studio autofocus: %s (%g m the last time, slider at %g when it opened)", now == 1 ? "on the character" : "left to the slider", (double)b.metres, (double)b.start);
    was = now;
}
#endif
