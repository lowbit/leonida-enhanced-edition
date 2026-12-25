/* Which version of GTA VI is this, and may Leonida touch it at all? Nothing of the game is read or written before identify_game has
   said yes, and nothing ever is in a game it refused.
   Up to firmware 13.60 the code is compared through the direct map (phys_mem.h). From 14.00 on that very read takes the console down
   when the game is a PS Store copy, whose code can only be run there. So the console is asked through mdbg first (game_ask), which does
   no harm, and the direct map is not used on a game before mdbg has handed out every window. mdbg_copyout itself, never
   proc_rw or kernel_proc_copyout: those go to the direct map when mdbg refuses.
   Included by main.c. */
#ifndef LEONIDA_IDENTIFY_H
#define LEONIDA_IDENTIFY_H

/* A test build (make TEST=route or TEST=locked): 1 = asks mdbg first on any firmware, 2 = and takes every answer for "not handed out" */
#ifndef TEST_ROUTE
#define TEST_ROUTE 0
#endif
#define TEST_WORDS (TEST_ROUTE == 2 ? "every GTA VI is taken for one whose code the console locks" : \
                    "GTA VI's code is asked for through mdbg first, on any firmware")

#define UNREAD_WORDS "could not read the code of this GTA VI, so nothing was changed (see payload.log)."
#define ASK_FW      0x14000000u
#define ASK_MS      30000        /* no less patient than below 14.00 (4000 looks): a copy that is only slow is not refused */
#define ASK_FAST_MS 3000         /* so long it is asked every 5 ms, then every 100 ms */

/* One core per supported version of the game, the newest first (game/<version>/build.h names them). */
extern const struct game_core core_01003001, core_01002001;
static const struct game_core *const CORES[] = { &core_01003001, &core_01002001 };
#define NCORES (sizeof CORES / sizeof CORES[0])

static int game_read(uint64_t va, void *buf, size_t len) {
    return phys_rw(va, buf, len, 0);
}
static pid_t g_ask_pid;
static int mdbg_read(uint64_t va, void *buf, size_t len) {
    uint8_t away[64];
    if (TEST_ROUTE != 2) return mdbg_copyout(g_ask_pid, (intptr_t)va, buf, len);
    (void)mdbg_copyout(g_ask_pid, (intptr_t)va, away, len < sizeof away ? len : sizeof away);
    return 0;
}
static int ask_first(void) {      /* 0 = the firmware is not known: asked as well */
    uint32_t fw = kernel_get_fw_version();
    return TEST_ROUTE || !fw || fw >= ASK_FW;
}

/* The game that was refused because the console did not hand out its code. It stays refused until its process is gone, also when the
   list of processes misses it for a moment and main.c finds it again. */
static struct { pid_t pid; struct timeval start; } g_refused;
static int refused_before(pid_t pid) {
    return pid == g_refused.pid && g_refused.start.tv_sec && g_refused.start.tv_sec == g_gta_start.tv_sec &&
           g_refused.start.tv_usec == g_gta_start.tv_usec;
}

/* Called for every launch, including a payload restart: the core for this game, NULL = leave it alone. Wait for
   readable text without stopping the game. A mismatch is final for this launch, and nothing is written to that game:
   the player is told once, with the versions this build is for. */
static const struct game_core *identify_game(pid_t pid, uint64_t *base) {
    const struct game_core *core = NULL;
    enum game_build result = GAME_UNREADABLE;
    enum window_answer got = WINDOW_NOT_IN;
    const int ask = ask_first();
    const int64_t begin = ask ? now_ms() : 0;
    uint64_t base_ok = 0, cr3_ok = 0;                 /* the game whose code mdbg handed out */
    int looks = 0;
    char how[96] = "";
    if (ask) {
        if (refused_before(pid)) return NULL;
        g_ask_pid = pid;
        lg_step("GTA VI found: its code is asked for through mdbg. Nothing is read through the direct map before mdbg has handed it out");
    }
    for (int i = 0; ask ? now_ms() - begin < ASK_MS : i < 4000; i++) {
        *base = eboot_base(pid);
        if (*base && (g_cr3 = proc_cr3(pid))) {
            if (ask && (*base != base_ok || g_cr3 != cr3_ok)) {
                looks++;
                result = game_ask(CORES, NCORES, *base, mdbg_read, &core, &got);
                if (result == GAME_MISMATCH) break;
                if (result == GAME_MATCH) {           /* once more from the top: is it still the same game? */
                    base_ok = *base; cr3_ok = g_cr3;
                    result = GAME_UNREADABLE;
                    continue;
                }
            } else {
                result = game_pick(CORES, NCORES, *base, game_read, &core);
                if (result != GAME_UNREADABLE) break;
            }
        }
        if (i % 20 == 0 && find_gta() != pid) return NULL;
        const int slow = ask && now_ms() - begin >= ASK_FAST_MS;
        usleep(slow ? 100000 : 5000);
        if (slow && find_gta() != pid) return NULL;   /* right before the next look: none goes to a game that has closed */
    }
    if (ask) snprintf(how, sizeof how, ", asked through mdbg %d time%s, known %lld ms after it was found", looks, looks == 1 ? "" : "s",
                      (long long)(now_ms() - begin));
    if (result == GAME_MATCH && core->settings()) {
        lg("GTA VI %s %s pid %d base 0x%llx (title ID accepted: its code matches%s)", g_gta_title, core->version, pid,
           (unsigned long long)*base, how);
        return core;
    }
    if (ask && result == GAME_UNREADABLE) {
        if (find_gta() != pid) return NULL;           /* it closed meanwhile: nothing to tell */
        if (got == WINDOW_LOCKED || got == WINDOW_REFUSED) {
            g_refused.pid = pid; g_refused.start = g_gta_start;
            lg("GTA VI %s pid %d left alone: the console does not hand out its code (mdbg %s, %d looks in %lld ms)", g_gta_title, pid,
               got == WINDOW_LOCKED ? "says done and copies nothing" : "refuses", looks, (long long)(now_ms() - begin));
            if (got == WINDOW_LOCKED)
                notify("this firmware locks the code of a PS Store copy of GTA VI, and this looks like one. Leonida left the game alone, "
                       "nothing was changed. PS Store copies are not supported on this firmware.");
            else notify(UNREAD_WORDS);                /* an error is not the sign of a locked copy */
            return NULL;
        }
    }
    char known[64] = "";                              /* the versions this build is ready for, newest first */
    int ready = 0;
    for (size_t i = 0; i < NCORES; i++) {
        if (!CORES[i]->settings()) continue;
        size_t k = strlen(known);
        snprintf(known + k, sizeof known - k, "%s%s", ready++ ? " and " : "", CORES[i]->version);
    }
    lg("GTA VI %s pid %d skipped (%s%s, expected %s)", g_gta_title, pid, result == GAME_MATCH ? core->version :
       result == GAME_MISMATCH ? "different executable" : "executable unreadable",
       result == GAME_MATCH ? ": not ready in this build" : "", known);
    if (result == GAME_UNREADABLE)
        notify(UNREAD_WORDS);
    else
        notify("this GTA VI (%s) is a version Leonida " VERSION " does not know, or another mod changed its code: nothing was "
               "changed. It is for GTA VI %s.", g_gta_title, known);
    return NULL;
}
#endif
