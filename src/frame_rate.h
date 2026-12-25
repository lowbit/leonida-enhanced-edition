/* 60 and 40 FPS and the 120 Hz output they need. Included by vipatch.c, whose hz_install puts the hook of 120 Hz in. */
#ifndef LEONIDA_FRAME_RATE_H
#define LEONIDA_FRAME_RATE_H

static int g_hz_state; static int64_t g_hz_t0; static uint32_t g_hz_nre;
static const char *g_hz_off;   /* why 120 Hz cannot come on in this launch; NULL = it can (or not known yet) */
static const char HZ_LATE[] = "the payload started after GTA";   /* g_hz_off when the late load itself is the reason */
static int hz_wanted(void) { int gi = cfg_index("120 Hz"); return gi >= 0 && g_on[gi]; }

/* HAS_DATA_LOOK (data_code.h of a version): a place without original bytes is written only when it holds what it should.
   Elsewhere this is always 1 and costs nothing. */
#if HAS_DATA_LOOK
static int frame_data_ok(void) {                   /* FRAME_US 5 to 100 ms or not set yet, FRAMELOCK auto or 0 to 4 refreshes */
    uint32_t us = 0; uint8_t lock = 0;
    if (phys_rw(g_base + FRAME_US, &us, 4, 0) || phys_rw(g_base + FRAMELOCK, &lock, 1, 0)) { lg("frame time: not readable, left alone"); return 0; }
    if ((!us || (us >= 5000 && us <= 100000)) && (lock == 0xFF || lock <= 4)) return 1;
    lg("frame time: %x holds %u, %x holds 0x%02x, not a frame time and lock: left alone", FRAME_US, us, FRAMELOCK, lock);
    return 0;
}
#else
static int frame_data_ok(void) { return 1; }
#endif

/* 120 Hz + 60 FPS pacing (issue #111: flicker on a PS5 Pro): with frame lock auto the game shows each frame for
   60 / fps refreshes (0x43581AD, clamp 1..4; two more copies). Our 60 FPS sets fps = 60, so at 120 Hz that is 1 refresh
   and frames are shown for uneven times. Like HSgod's payload (ps5-fpsunlocker-gta6, built-in 120 Hz) the 60 / 61
   constants become 120 / 121 while 120 Hz is on: 120 / 60 = 2 refreshes = even 60 FPS. Only with 60 FPS (40 FPS uses its
   own fixed lock); never when 120 Hz did not come on (60 FPS would become 30). */
static void hz_pacing(void) {
    int g60 = cfg_index("60 FPS"), g40 = cfg_index("40 FPS");
    if (g60 < 0 || !g_on[g60] || (g40 >= 0 && g_on[g40])) { lg("120 Hz pacing: left stock (60 FPS not the active cap)"); return; }
    if (group_state(g_base, &GROUPS[g60]) != S_DONE) { lg("120 Hz pacing: 60 FPS bytes did not match"); return; }
    if (!frame_data_ok()) return;
    int st = lines_state(gHZK, N_LINES(gHZK));
    if (st != S_DONE) {
        if (st != S_ORIG) { lg("120 Hz pacing: SKIPPED (bytes not " GAME_VERSION " originals)"); return; }
        if (lines_write(gHZK, N_LINES(gHZK), 1)) { lg("120 Hz pacing: write FAILED"); return; }
    }
    /* the byte holds the interval the game already picked (1 with the old constants): set it back to auto (0xFF, like
       HSgod's SetFlipRate recalculation) so the game picks again with 120 -> 2 (console 2026-12-01: 0x01 -> 0x02) */
    uint8_t lock = 0, ff = 0xFF;
    phys_rw(g_base + FRAMELOCK, &lock, 1, 0);
    phys_rw(g_base + FRAMELOCK, &ff, 1, 1);
    lg("120 Hz pacing: each 60 FPS frame on 2 refreshes (frame lock was 0x%02x, set to auto)", lock);
}
/* 40 FPS = 3 refreshes per frame: 40 at 120 Hz, but 20 at 60 Hz. It goes in only once 120 Hz is on in this launch:
   patch_game leaves it to hz_tick (g_40_wait), which writes it when 120 Hz comes on and leaves it out when it does not.
   So the game keeps its own 30 until then, and 40 FPS never has to be taken out of running code. */
static int g_40_wait;
static void fps40_left_out(const char *why) {
    lg("40 FPS: left out this launch (120 Hz is not on: %s); at 60 Hz it would run at 20 FPS, so the game keeps its"
       " own 30", why);
}
static void fps40_in(void) {
    if (!g_40_wait) return;
    g_40_wait = 0;
    const struct pgroup *g = &GROUPS[cfg_index("40 FPS")];
    int st = group_state(g_base, g), r = -1;
    if (st == S_ORIG && !kill(g_pid, SIGSTOP)) {   /* code changes with the game's threads stopped, as hz_install */
        usleep(10000);                              /* a moment for every thread to reach the stop */
        st = proc_cr3(g_pid) == g_cr3 ? group_state(g_base, g) : S_FAIL;
        if (st == S_ORIG && frame_data_ok() && !(r = apply_group(g_base, g))) {
            uint32_t us = 1000000 / 40; uint8_t lock = 3;   /* the frame time the game computed at 30; 3 vblanks = 40 */
            phys_rw(g_base + FRAME_US, &us, 4, 1);
            phys_rw(g_base + FRAMELOCK, &lock, 1, 1);
        }
        kill(g_pid, SIGCONT);
    }
    if (!r) lg("40 FPS: applied (120 Hz is on: 3 refreshes per frame = 40)");
    else if (st != S_ORIG) lg("40 FPS: SKIPPED (bytes are not " GAME_VERSION " originals, state %d)", st);
    else lg("40 FPS: SKIPPED (the game could not be stopped to write it, or a write FAILED)");
}
static int hz_installed(void) {
    uint64_t slot = 0;
    return !phys_rw(g_base + HZ_GOT, &slot, 8, 0) && slot == g_base + HZ_CAVE && lines_state(gHZ, N_LINES(gHZ)) == S_DONE;
}
/* Another mod wrote over the hook after the game opened its screen: the slot goes back to the game's own function, so
   the next screen open cannot run into the other code. The output stays at 120 Hz. */
static void hz_guard(void) {
    uint64_t slot = 0, real = 0;
    if (phys_rw(g_base + HZ_GOT, &slot, 8, 0) || slot != g_base + HZ_CAVE) return;
    int st = lines_state(gHZ, N_LINES(gHZ));
    if (st == S_DONE || st == S_FAIL || phys_rw(g_base + HZ_S, &real, 8, 0) || !real) return;
    int r = phys_rw(g_base + HZ_GOT, &real, 8, 1);
    lg("120 Hz: another mod wrote over the screen hook: hook taken out rc %d", r);
}
/* 120 Hz could not be set up after the game started: say why; 40 FPS, if it waited for 120 Hz, stays out */
static void hz_failed(const char *why) {
    g_hz_state = 3;
    if (g_hz_off) return;                                   /* already said at game start */
    g_hz_off = why;
    if (!g_40_wait) return;
    g_40_wait = 0;
    fps40_left_out(why);
    notify("120 Hz did not come on (%s): 40 FPS left out, the game runs at 30", why);
}
static void hz_tick(void) {
    if (!hz_wanted() || g_hz_state > 2) return;
    if (g_hz_off) { g_hz_state = 3; return; }   /* decided at game start (late load, or an earlier run's result) */
    if (g_hz_state == 2) {
        /* v5: the cave asks for 120 Hz on every sceVideoOutOpen (like HSgod's wrapper), so there is no late call any more
           (one switch). For the log: how often the game opened the screen, and the result after the last open. */
        uint32_t r[4] = { 0, 0, 0, 0 }, nopen = 0;                  /* stat, r1, r2, handle */
        if (phys_rw(g_base + HZ_S + 24, r, 16, 0) || phys_rw(g_base + HZ_S + 0x28, &nopen, 4, 0)) return;
        check_value("120 Hz", r[0] == 1, "screen opened %u time(s), result 0x%x", nopen, r[2]);
        if (nopen != g_hz_nre) {
            g_hz_nre = nopen;
            lg("120 Hz: screen opened %u time(s); last handle 0x%x IsOutputSupported = 0x%x ConfigureOutput = 0x%x", nopen, r[3], r[1], r[2]);
        }
        return;
    }
    if (!hz_installed()) { hz_failed("screen hook missing or changed"); return; }
    if (g_hz_state == 0) {
        g_hz_state = 1; g_hz_t0 = now_ms(); return;
    }
    uint32_t r[4] = { 0, 0, 0, 0 };                                 /* stat, r1, r2, handle */
    if (phys_rw(g_base + HZ_S + 24, r, 16, 0)) return;
    if (!r[0]) { if (now_ms() - g_hz_t0 > 60000) { lg("120 Hz: Open never ran"); hz_failed("the game did not open its screen through the hook"); } return; }
    lg("120 Hz: handle 0x%x IsOutputSupported = 0x%x ConfigureOutput = 0x%x", r[3], r[1], r[2]);
    g_hz_state = 2;
    if (r[0] != 1) { lg("120 Hz: not supported by this display, staying at 60 Hz"); hz_failed("the display does not take 120 Hz"); return; }
    /* 40 FPS goes in now, with its lock of 3 vblanks = 40 at 120 Hz (as with PS Patch System 120 Hz forced); 60 FPS
       gets hz_pacing() */
    lg("120 Hz: on (one switch)");
    notify("120 Hz on");
    hz_pacing();
    fps40_in();
}
#endif
