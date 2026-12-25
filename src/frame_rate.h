/* 60 and 40 FPS, the 120 Hz output they need, and the speed of the game on it. Included by vipatch.c, whose hz_install puts the
   hook of 120 Hz in.
   The game's clock counts every picture as at least 1/30 s (SPEED_STEP), however short it was. With its own 30 FPS it shows each
   picture for two refreshes: right at 60 Hz, up to twice too fast at 120 Hz. 60 and 40 FPS both make that step small. So 120 Hz is
   switched on only with one of the two chosen, and should the chosen one not go in, the step alone is made small (speed_right). */
#ifndef LEONIDA_FRAME_RATE_H
#define LEONIDA_FRAME_RATE_H

static int g_hz_state; static int64_t g_hz_t0; static uint32_t g_hz_nre;
static const char *g_hz_off;   /* why 120 Hz cannot come on in this launch; NULL = it can (or not known yet) */
static const char HZ_LATE[] = "the payload started after GTA";   /* g_hz_off when the late load itself is the reason */
static const char HZ_30[] = "neither 60 nor 40 FPS is on, and the game's own 30 FPS stays at 60 Hz";
static int g_hz_hook;          /* our hook was in this game when it was patched, from this run or an earlier one */
static int g_40_wait;          /* 40 FPS waits for 120 Hz (fps40_in) */
static int g_rate_told;        /* the player knows that 60 or 40 FPS is not in, or it is in */
static int g_steps;            /* how often SPEED_STEP was made small on its own in this game */

static int rate_chosen(void) {                         /* the group that goes in, -1 = the game's own 30 FPS */
    int g60 = cfg_index("60 FPS"), g40 = cfg_index("40 FPS");
    return g60 >= 0 && g_on[g60] ? g60 : g40 >= 0 && g_on[g40] ? g40 : -1;
}
static int hz_wanted(void) { int gi = cfg_index("120 Hz"); return gi >= 0 && g_on[gi] && g_hz_off != HZ_30; }
static void rate_new_game(uint64_t base) {             /* before the hook goes in */
    uint64_t slot = 0;
    g_hz_off = NULL; g_hz_hook = g_40_wait = g_rate_told = g_steps = 0;
    if (!hz_wanted()) g_hz_off = "120 Hz is off in settings.txt";
    /* a game that an earlier run put the hook in has 120 Hz already, whatever is chosen now */
    else if (rate_chosen() < 0 && (phys_rw(base + HZ_GOT, &slot, 8, 0) || slot != base + HZ_CAVE)) g_hz_off = HZ_30;
}

/* HAS_DATA_LOOK (data_code.h of a version): a place without original bytes is written only when it holds what it should.
   Elsewhere this is always 1 and costs nothing. */
#if HAS_DATA_LOOK
#define FRAME_US_START 1000    /* the game's own start code writes it (0x8504D29; 01.003.001: 0x84799B9), until its settings are read */
static int frame_data_ok(void) {                   /* FRAME_US not set yet, the start value or 5 to 100 ms, FRAMELOCK auto or 0 to 4 refreshes */
    uint32_t us = 0; uint8_t lock = 0;
    if (phys_rw(g_base + FRAME_US, &us, 4, 0) || phys_rw(g_base + FRAMELOCK, &lock, 1, 0)) { lg("frame time: not readable, left alone"); return 0; }
    if ((!us || us == FRAME_US_START || (us >= 5000 && us <= 100000)) && (lock == 0xFF || lock <= 4)) return 1;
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
static void fps40_left_out(const char *why) {
    g_rate_told = 1;                               /* the caller does, with the reason */
    lg("40 FPS: left out this launch (120 Hz is not on: %s); at 60 Hz it would run at 20 FPS, so the game keeps its"
       " own 30", why);
}
static void fps40_in(void) {
    if (!g_40_wait) return;
    g_40_wait = 0;
    const struct pgroup *g = &GROUPS[cfg_index("40 FPS")];
    const char *why = "the game could not be stopped to write it";
    int st = group_state(g_base, g), r = -1;
    if (st == S_ORIG && !kill(g_pid, SIGSTOP)) {   /* code changes with the game's threads stopped, as hz_install */
        usleep(10000);                              /* a moment for every thread to reach the stop */
        st = proc_cr3(g_pid) == g_cr3 ? group_state(g_base, g) : S_FAIL;
        if (st == S_ORIG && !frame_data_ok()) why = "its frame time is not as expected";
        else if (st == S_ORIG && (r = apply_group(g_base, g))) why = "a write FAILED";
        else if (st == S_ORIG) {
            uint32_t us = 1000000 / 40; uint8_t lock = 3;   /* the frame time the game computed at 30; 3 vblanks = 40 */
            phys_rw(g_base + FRAME_US, &us, 4, 1);
            phys_rw(g_base + FRAMELOCK, &lock, 1, 1);
        }
        kill(g_pid, SIGCONT);
    }
    if (!r) lg("40 FPS: applied (120 Hz is on: 3 refreshes per frame = 40)");
    else if (st == S_DONE) lg("40 FPS: already in place");
    else if (st == S_ORIG) lg("40 FPS: SKIPPED (%s)", why);
    else lg("40 FPS: SKIPPED (bytes are not " GAME_VERSION " originals, state %d)", st);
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

/* The first line of 60 and of 40 FPS: the least time a picture counts for in the game's clock, a float in the game's data. The game writes
   it only where it applies its settings, so one write and a look every second are enough: no code is changed, no thread stopped.
   Another mod's value that is too large for 120 Hz goes too: with the small one the clock takes the real time, whatever the frame rate. */
#define SPEED_STEP (&g0[0])
#define STEP_FITS  (1.0f / 60)     /* at 120 Hz the game's own 30 FPS shows up to 60 pictures */
static int speed_right(void) {     /* 1 = the game runs at the right speed at 120 Hz (again), 0 = could not be written, -1 = not known now */
    float step = 0;
    if (phys_rw(g_base + SPEED_STEP->rva, &step, 4, 0) || proc_cr3(g_pid) != g_cr3) return -1;
    if (step <= STEP_FITS) return 1;
    int r = lines_write(SPEED_STEP, 1, 1);
    if (++g_steps <= 5) lg("120 Hz: every picture counts for %.4f s or more, with which the game would run too fast: %s (rva %x, time %d)",
                           (double)step, r ? "taking that out FAILED" : "taken out", SPEED_STEP->rva, g_steps);
    return !r;
}
static int hz_on(void) {                               /* the game's screen was opened at 120 Hz through our hook */
    uint32_t stat = 0;
    return g_hz_hook && !phys_rw(g_base + HZ_S + 24, &stat, 4, 0) && stat == 1;
}
static void rate_tick(void) {                          /* once a second, after hz_tick */
    if (g_40_wait) return;                             /* 40 FPS brings the small step with it */
    int on = hz_on(), i = rate_chosen();
    int right = on ? speed_right() : 1;
    if (g_rate_told || i < 0 || right < 0) return;
    if (hz_wanted() && !g_hz_off && g_hz_state < 2) return;   /* 120 Hz may still come; "120 Hz on" is said first */
    int st = group_state(g_base, &GROUPS[i]);
    if (st == S_FAIL) return;
    g_rate_told = 1;
    if (st == S_DONE || (!on && GROUPS[i].l != g40)) return;   /* 60 FPS missing at 60 Hz: patch_game counted it as skipped */
    lg("%s: not in this game (state %d), 120 Hz %s, speed %s", GROUPS[i].name, st, on ? "on" : "off", right ? "right" : "NOT known");
    if (!on) notify("40 FPS could not go in. See payload.log.");
    else if (right) notify("%s could not go in. The speed of the game stays right. See payload.log.", GROUPS[i].name);
    else notify("%s could not go in, and GTA VI may run too fast. If it does, turn 120 Hz off and restart it.", GROUPS[i].name);
}
#endif
