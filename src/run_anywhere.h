/* Run Anywhere row: the payload's side of asm/run_anywhere.asm. Included by vipatch.c. */
#ifndef LEONIDA_RUN_ANYWHERE_H
#define LEONIDA_RUN_ANYWHERE_H

#define RA_BOX 0xE827100u
struct ra_box { uint32_t held, last; };   /* asm/run_anywhere.asm */

static int rar_get(void) { return g_own ? live_get("Run anywhere") : -1; }
static int rar_set(int v) { return live_set("Run anywhere", v); }
/* Once a second in the game. Reads only. */
static void ra_tick(void) {
    int i = cfg_index("Run anywhere");
    struct ra_box b;
    if (!g_play_s || i < 0 || !g_on[i]) return;
    if (rar_get() != 1 || phys_rw(g_base + RA_BOX, &b, sizeof b, 0)) { check_none("Run anywhere"); return; }   /* its code is not in: no "ok" from here */
    if (b.held) check_value("Run anywhere", CHECK_OK, "a walk-only area held back %u times, the last one %08x", b.held, b.last);
    else check_value("Run anywhere", CHECK_WAITS, "he was in no walk-only area yet");
}
#endif
