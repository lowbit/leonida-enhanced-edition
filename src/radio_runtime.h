/* Custom radio: everything the payload does for it while the game runs. Included by vipatch.c. */
#ifndef LEONIDA_RADIO_RUNTIME_H
#define LEONIDA_RADIO_RUNTIME_H

/* ---- Radio. The music is played by a process of its own (vi-radio.elf, radio/player/), which player.c starts on the home
   screen: here it is only told which game to play for (radio_attach) and what the player of the game does (player_cmd).
   Patch group "Custom radio" = the game's side of the station (asm/radio_station.asm). Driver (main thread only): once the
   radio list is stable, the hidden station goes onto the wheel as Custom (ri_unlock); the game decides where it is heard. */
#include "label_text.h"    /* radio-wheel label match, shared with tests/test_label_text.c */
#include "radio/game_data.h"
#include "data_radio.h"
#include "player.h"
#include "radio_scan.h"             /* #204: root + first-level album folders, same places the player scans */
static int music_present(void) {
    if (dir_has_music(RADIO_DIR)) return 1;
    for (int u = 0; u < 8; u++) { char p[32]; snprintf(p, sizeof p, "/mnt/usb%d/radio", u); if (dir_has_music(p)) return 1; }
    if (dir_has_music("/mnt/ext0/radio")) return 1;
    return 0;
}
/* Radio Volume row (LEONIDA > Radio, row 10): 0..10 = 0..100 % of the player's own stream (vi-radio.elf "vol N"). Not the game or the PS5 system volume. Default 10 (100 %, RADVOL_DEF; the player's own default is 70).
   Saved in radiovol.txt; written into radio.txt before the player gets a game, so it begins at that level with no notification. */
#define RADVOL_FILE DIR_ "/radiovol.txt"
#include "radio_volume.h"
static int g_rv_last = -1;
static uint32_t radvol_saved(void) {
    FILE *m = fopen(RADVOL_FILE, "r"); int s = (int)RADVOL_DEF;
    if (m) { if (fscanf(m, "%d", &s) != 1) s = (int)RADVOL_DEF; fclose(m); }
    return s < 1 || s > 10 ? RADVOL_DEF : (uint32_t)s;     /* 0 is never restored (user 2026-12-03: it went silent by itself) */
}
static void radvol_save(uint32_t v) { FILE *m = fopen(RADVOL_FILE, "w"); if (m) { fprintf(m, "%u\n", v); fclose(m); } }
static void radio_txt_volume(int pct) {      /* volume= line of the player's radio.txt (other lines kept as they are) */
    char buf[2048], out[2200]; size_t n = 0, o = 0; int done = 0;
    FILE *f = fopen(RADIO_DIR "/radio.txt", "r");
    int had = f != NULL;
    if (f) { n = fread(buf, 1, sizeof buf - 1, f); fclose(f); }
    buf[n] = 0;
    if (!had) {                              /* the first radio.txt */
        o = (size_t)snprintf(out, sizeof out, "# Leonida Enhanced radio. Put music (mp3 / flac / wav / ogg) in /data/leonida-ee/radio/ or USB:/radio/\n"
            "shuffle=1\nvolume=%d\n"
            "# autostart=1: play right away; 0: wait for Radio -> On in the LEONIDA tab\nautostart=0\n", pct);
    } else {
        for (char *l = buf; *l && o < sizeof out - 64;) {
            char *e = strchr(l, '\n'); size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
            if (!strncmp(l, "volume=", 7)) { o += (size_t)snprintf(out + o, sizeof out - o, "volume=%d\n", pct); done = 1; }
            else { memcpy(out + o, l, len); o += len; }
            l += len;
        }
        if (!done) o += (size_t)snprintf(out + o, sizeof out - o, "%svolume=%d\n", (o && out[o - 1] != '\n') ? "\n" : "", pct);
    }
    if ((f = fopen(RADIO_DIR "/radio.txt", "w"))) { fwrite(out, 1, o, f); fclose(f); }
}
/* Custom radio is off by default (user 2026-12-01): "Custom radio=1" in settings.txt turns on the patches, the Custom
   station and the player together */
static int radio_wanted(void) { int i = cfg_index("Custom radio"); return i >= 0 && g_on[i]; }
static int g_player;                        /* this game: who plays (PLAYER_... in player.h) */
static time_t g_player_t;                   /* folders.txt is this game's once it is not older than this (fic_ready) */
/* The player that runs since the home screen gets this game: it looks for the songs again (new ones, USB sticks), starts every
   folder at a new place and stays paused until the station is on the wheel. */
static void radio_attach(void) {
    g_player = PLAYER_NONE;
    mkdir(RADIO_DIR, 0777);
    if (!music_present()) { lg("Radio: no music in " RADIO_DIR " or USB:/radio or /mnt/ext0/radio"); return; }
    if (!access(RADIO_DIR "/tv.txt", F_OK)) lg("Radio: tv.txt is no longer used, the music comes from the game's own radio");
    radio_txt_volume((int)radvol_saved() * 10);
    time_t t = time(NULL);
    g_player = player_attach(g_pid, g_base + RADIO_STATE, g_base + RADIO_SONG, g_base + RVA_GAME_MS);
    g_player_t = g_player == PLAYER_OURS ? t : 1;          /* another mod's player: the folders.txt that is there stands */
}
static void radvol_tick(void) {
    if (!g_game || !row_here(OWNTOG_TITLE_10, joaat_l("vip_radio_vol"))) { g_rv_last = -1; return; }
    uint32_t v = 0;
    if (g_rv_last < 0) {                      /* first sight this launch: the saved value into the row */
        v = radvol_saved();
        if (phys_rw(g_base + OWNTOG_VAL_10, &v, 4, 1)) return;
        g_rv_last = (int)v; lg("Radio Volume row: restored %u (%u %%)", v, v * 10);
        return;
    }
    if (phys_rw(g_base + OWNTOG_VAL_10, &v, 4, 0)) return;
    if (v > 10) { v = 10; phys_rw(g_base + OWNTOG_VAL_10, &v, 4, 1); }
    if ((int)v == g_rv_last) return;
    const char *why = radvol_refused(v, g_rv_last);
    if (why) {
        uint32_t keep = (uint32_t)g_rv_last;
        phys_rw(g_base + OWNTOG_VAL_10, &keep, 4, 1);
        lg("Radio Volume row: ignored %u (was %d: %s), kept %u", v, g_rv_last, why, keep);
        return;
    }
    g_rv_last = (int)v; radvol_save(v); radio_txt_volume((int)v * 10);
    char c[16]; snprintf(c, sizeof c, "vol %u", v * 10);
    if (g_player) player_cmd(c);                  /* no message: the row shows it, and it is heard */
    else switched("Radio volume %u%%", v * 10);
    lg("Radio Volume row: set %u (%u %%)%s", v, v * 10, g_player ? ", sent to the player" : ", no player in this game (radio.txt only)");
}
static int rc_rd(uint64_t a, void *v, size_t n) { return proc_rw(g_pid, a, v, n, 0); }
static int rc_wr(uint64_t a, const void *v, size_t n) {
    uint8_t chk[0x18];
    if (proc_rw(g_pid, a, (void *)v, n, 1)) return -1;
    if (n <= sizeof chk && (rc_rd(a, chk, n) || memcmp(chk, v, n))) return -2;
    return 0;
}
static int g_rc_state, g_rc_stable, g_rc_play; static uint64_t g_rc_obj;   /* g_rc_state: 0 waiting, 2 on the wheel, -1 not in this game */
/* Name (RADIO-SYSTEM.md sec. 11-13, live-proven capture): the wheel only works with real game text objects. After the
   UI entry write, a one-shot capture cave (runs\radiosys\capture2.asm, 179 B at CAP_CAVE) is chained in front of the
   payload names cave: site 0x1E19C40. When the wheel asks key 0xFD094486, the cave
   runs the original lookup and stores the object ptr (0xE6E3180), a hit count (0xE6E3188) and a copy (0xE6E3190).
   v2: the cave itself writes "Custom\0" into that object's string right away (same checks: vtable GAME_TEXT_VTABLE, >= 7
   chars; counter 0xE6E318C), so the first wheel view already reads "Custom". rc_fast (250 ms) then re-checks (or writes
   it if the cave did not) and takes the capture off the site. Other keys go to the names cave as before. */
static int g_rc_cap;                          /* 0 off, 1 waiting for the wheel, 2 done */
static int rc_cap_reuse(void);
static void rc_cap_install(void) {
    uint8_t cave[179], cur[179]; int capture;
    if (g_rc_cap == 1) return;                /* still waiting for the wheel */
    if (!g_tab_ready) {                       /* the capture chains to the tab's names jump: without the tabs, no name */
        static int64_t said;
        if (now_ms() - said > 60000) { said = now_ms(); lg("Radio: the LEONIDA tabs are not in this game: Custom plays without its name and song line"); }
        return;
    }
    if (rc_cap_reuse()) return;
    hexb(CAP_HEX, cave, sizeof cave);
    if (names_site_read(g_base, &capture)) { lg("Radio: names site is not the payload names jump: name capture skipped"); return; }
    if (phys_rw(g_base + CAP_CAVE, cur, sizeof cur, 0)) { lg("Radio: capture cave area unreadable: name capture skipped"); return; }
    for (size_t i = 0; i < sizeof cur; i++) if (cur[i] && cur[i] != cave[i]) { lg("Radio: capture cave area 0x%x not free: name capture skipped", CAP_CAVE); return; }
    static const uint8_t z[0x80];
    if (phys_rw(g_base + CAP_RES, (void *)z, sizeof z, 1) || phys_rw(g_base + CAP_CAVE, cave, sizeof cave, 1) ||
        names_site_capture(g_base, 1)) { lg("Radio: capture install write failed"); names_site_capture(g_base, 0); return; }
    g_rc_cap = 1;
    lg("Radio: name capture in (site 0x%x -> 0x%x): waiting for the wheel to ask key fd094486", CAP_SITE, CAP_CAVE);
}
static void rc_cap_poll(void) {
    if (g_rc_cap != 1) return;
    uint32_t hits = 0; uint64_t obj = 0;
    if (phys_rw(g_base + CAP_RES + 8, &hits, 4, 0) || !hits) return;
    phys_rw(g_base + CAP_RES, &obj, 8, 0);
    names_site_capture(g_base, 0);                /* off the site first */
    g_rc_cap = 2;
    uint64_t vt = 0, str = 0; char old[64] = {0};
    if (!obj || rc_rd(obj, &vt, 8) || rc_rd(obj + 8, &str, 8) || !str || rc_rd(str, old, sizeof old - 1)) {
        lg("Radio: name capture: object %llx unreadable (hits %u), site restored", (unsigned long long)obj, hits); return;
    }
    size_t n = strnlen(old, sizeof old - 1);
    lg("Radio: name capture: object %llx vtable %llx string %llx (%s; hits %u), site restored", (unsigned long long)obj,
       (unsigned long long)vt, (unsigned long long)str, text_id(old), hits);
    if (vt != g_base + GAME_TEXT_VTABLE) { lg("Radio: name capture: not the expected text class: not written"); return; }
    if (!strncmp(old, "Custom", 7)) { lg("Radio: name text already \"Custom\""); return; }
    if (n < 7) { lg("Radio: name text too short (%u): not written", (unsigned)n); return; }
    static const char nw[7] = { 'C', 'u', 's', 't', 'o', 'm', 0 };
    lg("Radio: name text -> \"Custom\" rc %d", rc_wr(str, nw, 7));
}
static int ri_unlock(uint64_t obj); static void ri_keep_listed(uint64_t obj, uint32_t count, uint32_t wheel);
static int g_ri_tries;                        /* failed ri_unlock runs this game (rc_tick) */
static uint64_t g_ri_fail_obj;                /* the list of the last failed run (object, count, wheel): no new try until */
static uint32_t g_ri_fail_count, g_ri_fail_wheel;   /* one of them changes; 0 = none failed this game */
#define RI_TRIES 5
static void rc_tick(void) {
    if (!radio_wanted()) return;
    {   /* every 30 s: the Custom radio guards (D4 random pick 0xE6E2F3C, next-skip 0xE6E2F50) */
        static int64_t next;
        if (now_ms() >= next) {
            uint32_t r = 0, n = 0;
            if (g_game && next && !phys_rw(g_base + RC_RANDOM_HITS, &r, 4, 0) && !phys_rw(g_base + RC_SKIP_HITS, &n, 4, 0))
                lg("Radio: guards: random pick %u, next-skip %u", r, n);
            next = now_ms() + 30000;
        }
    }
    if (g_own_pending) return;               /* its caves live in the own memory block: made first */
    if (!g_own) { if (g_rc_state >= 0) { lg("Radio: own memory block not in the game: Custom radio off this game"); g_rc_state = -1; } return; }
    if (g_rc_state < 0) return;
    if (g_player && player_gone()) {         /* asked from the attach on: a player that hears nothing opens its port again and again */
        g_player = PLAYER_NONE;
        if (g_rc_state == 2) {               /* before that the end of the wait below says it */
            check_value("Custom radio", CHECK_WRONG, "its player has ended");
            notify("Custom radio stopped: its player has ended. It is started again when you close GTA VI.");
        }
    }
    uint64_t obj = 0; uint32_t count = 0, wheel = 0; uint64_t ped = 0;
    rc_rd(g_base + RADIO_OBJECT, &obj, 8);
    if (obj) { rc_rd(obj + 0x840, &count, 4); rc_rd(obj + 0x964, &wheel, 4); }
    if (g_rc_state == 2) { ri_keep_listed(obj, count, wheel); return; }
    rc_rd(g_base + PLAYER_PED, &ped, 8);
    /* any list that stayed the same (count and wheel) for 10 s; ri_unlock finds the hidden station by its hash. An exact
       141 / 22 (or 23 with Custom already unlocked) would never start Custom in a game where the story has unlocked
       another station (The Vault starts locked; 117 of the 141 are hidden). */
    static uint32_t last_count, last_wheel;
    int same = count == last_count && wheel == last_wheel;
    last_count = count; last_wheel = wheel;
    if (!obj || !same || !count || count > 256 || !wheel || wheel > count || !ped || obj != g_rc_obj) { g_rc_obj = obj; g_rc_stable = 0; return; }
    if (g_ri_fail_count && obj == g_ri_fail_obj && count == g_ri_fail_count && wheel == g_ri_fail_wheel)
        return;                              /* the list a setup already failed on: wait until it changes */
    if (++g_rc_stable < 10) return;
    if (!g_player) {
        g_rc_state = -1;
        if (music_present()) {
            lg("Radio: no player in this game, Custom station not added");
            check_value("Custom radio", CHECK_WRONG, "no player in this game");
            notify("Custom radio is not in this game: its player only starts on the home screen. Close GTA VI, wait for the "
                   "message that Custom radio is ready, then start it again.");
        } else {
            lg("Radio: no music, Custom station not added");
            notify("Custom radio: no music found. Put MP3, FLAC, OGG or WAV files in " RADIO_DIR " (or a radio folder on "
                   "USB or extended storage), then start GTA VI again.");
        }
        return;
    }
    lg("Radio: radio list stable (%u / %u): the hidden station goes onto the wheel", count, wheel);
    int ru = ri_unlock(obj);
    if (!ru) { g_rc_state = 2; g_rc_play = 0; g_ri_fail_count = 0; return; }
    /* -1: the whole list was read and Custom's hidden station is not in it (a partial list during a long loading
       screen, say): wait until the list changes and is stable again. The same list is not tried again, so a
       loading screen of any length uses one try. -2: the list or one of its entries could not be read (an entry
       the game has not filled in yet, say): the same list is tried again after another 10 s. Both count
       against RI_TRIES per game. */
    g_rc_stable = 0;
    if (ru == -1) { g_ri_fail_obj = obj; g_ri_fail_count = count; g_ri_fail_wheel = wheel; }
    if (++g_ri_tries < RI_TRIES) lg(ru == -1 ? "Radio inject: setup %d of %d failed (count %u, wheel %u): Custom's station not found exactly once, waiting until the list changes"
                                             : "Radio inject: setup %d of %d failed (count %u, wheel %u): list not fully readable, trying again in 10 s",
                                    g_ri_tries, RI_TRIES, count, wheel);
    else { lg("Radio inject: setup failed %d times (count %u, wheel %u): Custom radio off this game", RI_TRIES, count, wheel); g_rc_state = -1; }
}
/* Radio combo (user 2026-12-01): while our music plays (D3 true), L3 + D-pad Right = next song, L3 + D-pad Left = previous
   song. Pad 0 = eboot + 0xDF7FCB0, held bits u32 +0x30: L3 0x200, Right 0x2000, Left 0x8000 (check on 01.003.001).
   Polled every 50 ms by game_loop while playing; acts on the press edge. Read only. */
#define PAD0_HELD (PAD0 + 0x30u)
static uint32_t g_pad_last;
/* R2 / L2 with the radio wheel open on Custom = next / previous song (the wheel's own L1 / R1 change station). From
   lowbit's viradio (PR #122, live-checked there): pad held R2 0x2, L2 0x1. Radio wheel open (issue #139, by lowbit, PR #174:
   the weapon wheel and slow-motion abilities set the same slow time bit 0x04 of 0xAD0E3DC, so R2 / L2 / L3 acted there
   too): bit 0x04 AND the radio wheel's own station callback is registered on the radio (radio_wheel_open, below). Custom
   highlighted: the wheel's newest entry is Custom's (wheel_custom_entry, below); radio on (+0x1008 == 1) with a playing
   emitter (+0xF90), game not paused (0xAD0E3DD == 0). Not asked here: that the radio is tuned to Custom ([radio+0xF68]):
   in a passenger seat that pointer is not Custom while Custom is highlighted and plays (#277, ShuaBlue's console
   trace), so R2 / L2 did nothing there. Only the live label's station hop (live_label=1) still asks for it.
   Press edge only; R2 / L2 (gas / brake in cars) do nothing outside that. Game-audio Custom only. */
/* Radio wheel open (lowbit, PR #174, console 2026-12-04). Scripts register station callbacks on the radio with native
   0x69EE2F0: radio object +0xD78 is their list (+0x10 u32 capacity, +0x14 u32 count, +0x18 entries), an entry is
   {vtable, +0x8 i32 kind (1), +0xC u32 script thread, +0x10 u32 function handle, +0x14 i32 registration id}. The radio
   wheel's script registers its callback in the frame the wheel opens and removes it in the frame it closes (all tabs,
   cars and on foot); none in the weapon wheel, the phone, the pause menu or the map. The entry must be the wheel's: its
   function handle (0x80000000 | heap << 28 | index << 4 | type, resolved like the game's 0x44586E0: the heap's context is
   one of the three at 0xAB193F8 with +0x17E8 == heap, its handle table of that type {u64 base, u32 capacity, u32 stride}
   at +0x15A8 + type * 0x40, the slot's low 56 bits point to the object) names a script delegate: +0x8 type descriptor
   0xA209120, +0x10 0, +0x18 u32 function reference = RW_CB_FN for the radio wheel. The registration id is remembered
   while the wheel stays open. Read only; any read that fails or does not fit = not the radio wheel. */
#define RO_CALLBACKS  0xD88u                  /* radio object: station callback list, {u32 capacity, u32 count, u64 entries} */
static uint32_t g_rw_cb;                      /* registration id of the radio wheel's callback while it is open; 0 = closed */
static int g_rw_seen;                         /* the wheel was open at a poll since ri_watch_leave last looked */
static int64_t g_rw_mm_since;                 /* Custom highlighted, radio tuned elsewhere: since when (0 = not now) */
static uint64_t g_rw_custom_veh, g_rw_custom_cur;   /* passenger seat (stall log): vehicle in which the open wheel last
                                                 showed Custom highlighted with the radio on and tuned elsewhere for 150 ms,
                                                 and that +0xF68; 0 = another entry, the driver's Custom, or not known */
static int g_rw_note;                         /* log lines written this game: 1 = wheel found,
                                                 4 = Custom highlighted with the radio tuned elsewhere (passenger) */
static uint32_t g_rw_other[8]; static int g_rw_nother;   /* other callback functions logged this game (RW_CB_FN check) */
static uint32_t cb_function(uint32_t h) {     /* the script function a callback's handle runs; 0 = none / not read */
    uint64_t ctx[3] = {0}, slot = 0, d[4] = {0}; uint32_t heap = 0, idx = (h >> 4) & 0xFFFF;
    struct { uint64_t base; uint32_t cap, stride; } t = {0};
    if (!(h & 0x80000000u) || rc_rd(g_base + SCR_HEAPS, ctx, sizeof ctx)) return 0;
    for (int i = 0; i < 3; i++) {
        if (!ctx[i] || rc_rd(ctx[i] + 0x17E8, &heap, 4) || heap != ((h >> 28) & 7)) continue;
        if (rc_rd(ctx[i] + 0x15A8 + (h & 0xF) * 0x40ull, &t, sizeof t) || !t.base || t.stride != 8 || idx >= t.cap ||
            rc_rd(t.base + idx * 8ull, &slot, 8)) return 0;
        slot &= 0x00FFFFFFFFFFFFFFull;
        if (!slot || rc_rd(slot, d, sizeof d) || d[1] != g_base + SCR_DELEGATE || d[2]) return 0;
        return (uint32_t)d[3];
    }
    return 0;
}
static int radio_wheel_open(uint64_t ro) {
    struct { uint32_t cap, count; uint64_t arr; } l = {0};
    struct { uint64_t vt; int32_t kind; uint32_t thread, fn, id; } e;
    uint64_t ent[16];
    if (rc_rd(ro + RO_CALLBACKS, &l, sizeof l) || !l.count || l.count > 16 || l.count > l.cap || !l.arr || rc_rd(l.arr, ent, l.count * 8ull)) return 0;
    for (uint32_t i = 0; i < l.count; i++) {
        if (!ent[i] || rc_rd(ent[i], &e, sizeof e) || e.vt != g_base + RW_CB_VT || e.kind != 1 || !e.id) continue;
        if (e.id == g_rw_cb) return 1;
        uint32_t fn = cb_function(e.fn);
        if (fn == RW_CB_FN) {
            if (!(g_rw_note & 1)) { g_rw_note |= 1; lg("Radio: radio wheel open: its station callback is registered (id %u, function %08x)", e.id, fn); }
            g_rw_cb = e.id; return 1;
        }
        /* each other function once (at most 8 a game): a radio wheel that logs one here has moved RW_CB_FN */
        int seen = 0;
        for (int k = 0; k < g_rw_nother; k++) seen |= g_rw_other[k] == fn;
        if (!seen && g_rw_nother < 8) {
            g_rw_other[g_rw_nother++] = fn;
            lg("Radio: station callback %u is not the radio wheel's (function %08x, handle %08x, want %08x): left out", e.id, fn, e.fn, RW_CB_FN);
        }
    }
    return 0;
}
static uint64_t g_ri_st;                      /* the unlocked Custom station (radio inject, set in ri_unlock) */
static int g_rw_entry = -1;                   /* the radio wheel's highlighted entry; -1 = wheel closed / not known yet */
static int wheel_on_custom(int need_tuned, uint32_t station_focus);   /* radio_label.h */
/* folders in Custom (issues #131 / #149): state shared by rc_pad and the picture's code below */
#define FIC_MAX RADIO_MAX_FOLDERS
static int g_fic_n = 1, g_fic_songs[FIC_MAX], g_fic_cover[FIC_MAX], g_fold;
static char g_fic_name[FIC_MAX][64];       /* folder names from folders.txt (station.txt, else the folder): wheel label, last-folder.txt */
static int g_fic_loaded;                   /* folders.txt read this game (the label needs it, also without the picture) */
static void fic_load(void);
static void ip_folder_changed(void);
static void fic_save(void) {                 /* remember the folder for the next game start (user 2026-12-04) */
    FILE *f = fopen(RADIO_DIR "/last-folder.txt", "w");
    if (f) { fprintf(f, "%s\n", g_fic_name[g_fold]); fclose(f); }
}
static void rc_pad(void) {
    if (!g_game || g_rc_state != 2 || !g_rc_play) { g_pad_last = 0; return; }
    uint32_t h = 0;
    if (rc_rd(g_base + PAD0_HELD, &h, 4)) return;
    static int64_t wheel_seen;
    int64_t now = now_ms();
    int open = wheel_on_custom(0, 0);         /* the radio wheel itself, not the weapon wheel (#174) */
    if (open) wheel_seen = now;
    int in_wheel = wheel_seen && now - wheel_seen <= 300;
    /* L3 with the wheel open on Custom = next folder, wrapping round (folders in Custom, issues #131 / #149). User
       2026-12-04: the wheel is held open with D-pad Left, so R3 there = R3 + Left = Freecam; L3 instead. The L3 + D-pad
       song skip is off while the wheel is open (L3 + the held Left would also be "previous song"). */
    if (in_wheel) {
        if ((h & 0x200) && !(g_pad_last & 0x200) && g_fic_n > 1) {
            int k = g_fold;
            for (int i = 0; i < g_fic_n; i++) { k = (k + 1) % g_fic_n; if (g_fic_songs[k]) break; }
            if (k != g_fold) {
                char c[24]; snprintf(c, sizeof c, "folder %d", k);
                player_cmd(c); g_fold = k; ip_folder_changed(); fic_save();
                lg("Radio: wheel open on Custom: L3: folder %d", k);
            }
        }
    } else {
        /* L3 + D-pad Right / Left = next / previous song, as in 1.9.2 */
        int nx = (h & 0x2200) == 0x2200, pv = (h & 0x8200) == 0x8200;
        int was_nx = (g_pad_last & 0x2200) == 0x2200, was_pv = (g_pad_last & 0x8200) == 0x8200;
        if (nx && !was_nx) { player_cmd("next"); lg("Radio: L3 + Right: next song"); }
        if (pv && !was_pv) { player_cmd("prev"); lg("Radio: L3 + Left: previous song"); }
    }
    /* R2 0x2 / L2 0x1 (console-measured: held words 0x8002 / 0x8001 with the wheel open).
       Issue #146 (R2 needed 2-3 presses): wheel_on_custom() measures the game clock rate over the time since its last
       call, and it was only called on a press -> the first press averaged over normal-speed gameplay (rate ~1 = "wheel not
       open") and was dropped; the next press 250 ms later worked. Now it runs every poll (rate always fresh) and a press
       counts if the wheel was open on Custom within the last 300 ms. A press = one trigger held 2 polls OR a quick tap
       (one trigger for 1 poll, then released). After a skip both triggers must be up for 150 ms (analog flicker gave
       prev + next pairs), plus 400 ms between skips. */
    static uint32_t trig; static int trig_n, trig_done, trig_in; static int64_t trig_lock, trig_up;
    uint32_t t = h & 3; int fire = 0; uint32_t which = 0;
    if (t == 1 || t == 2) {
        if (t == trig) trig_n++; else { trig = t; trig_n = 1; trig_in = open; }   /* #174: the press began in the radio wheel */
        trig_up = 0;
        if (trig_n == 2 && !trig_done) { fire = 1; which = t; }
    } else {
        if (!t && trig && trig_n == 1 && !trig_done) { fire = 1; which = trig; }   /* quick tap, already released */
        if (!t) { if (!trig_up) trig_up = now; if (now - trig_up >= 150) trig_done = 0; } else trig_up = 0;
        trig = 0; trig_n = 0;
    }
    if (fire && now >= trig_lock && trig_in) {
        int r2 = which == 2;
        player_cmd(r2 ? "next" : "prev");
        trig_lock = now + 400; trig_done = 1;
        lg("Radio: wheel open on Custom: %s: %s song", r2 ? "R2" : "L2", r2 ? "next" : "previous");
    }
    g_pad_last = h;
}
/* Radio inject: our songs through the game's own wave
   player. Cave radioinject/ (RI_CAVE_LEN B at RI_CAVE), entered from the wave player's GenerateFrame (radio_hook.h).
   State bss RADIO_STATE (struct RS in ri.c): +0 game malloc, +0x18 target station sound id,
   +0x20 gain, +0x24 headroom of Custom's game track, +0x2C "IRAD". The player (vi-radio.elf) fills the ring
   the cave allocates.
   T1 (console-proven 2026-12-01): any car station. T2: Custom = the real hidden station 0xFD094486 ("Thrillbilly", list
   index 40) unlocked onto the wheel (asset +0x1 flags &= ~0x30, asset +0xC order = last, radio +0x978 = 1 list changed);
   target = its sound id (station +0x8, 52 live). */
#include "ri_cave.h"
#include "radio_hook.h"
#define RI_MAGIC 0x44415249u
static int g_ri;                              /* 0 not yet, 1 installed, -1 off / failed (this game) */
static uint32_t g_ri_hr;                      /* this game: headroom bits of Custom's game track last logged */
static int g_ri_stay;                         /* stay cave (ri_stay): 0 not yet, 1 in, -1 off (this game) */
static uint64_t g_ri_malloc;
static uint32_t g_ri_target = 0xFFFF;
static uint64_t g_ri_st;                      /* the unlocked hidden station (T2) */
static uint32_t g_ri_ord, g_ri_fx;            /* asset +0xC order and +0x2C effect as ri_unlock left them */
static int g_ri_fx_known;                     /* 0: the effect could not be read, so g_ri_fx says nothing */
#define RI_HASH 0xFD094486u
#define RI_HIDDEN_LOCKED 0x3Cu                    /* station asset flags: field 2 hidden (0x30), field 1 locked (0x0C) */
/* T2: unlock the hidden station onto the wheel; name via the capture ("Custom"), picture: ri_picture.
   0 = done (g_ri_st set), -1 = the whole list read and it does not hold exactly one hidden station (none, or two with
   its hash), -2 = the list, a wheel entry, the station's flags or order unreadable, an unreadable hidden entry while
   the station is not found (it may be that one), the list changed while it was read, or a write failed. Unreadable
   hidden entries are logged and otherwise left alone once the station is found. Both failures leave g_ri_st unset;
   rc_tick counts them against RI_TRIES. The order goes in before the flags, so a failed write leaves Custom hidden;
   every write is idempotent, so a retry after a partial setup finishes it. */
static int ri_unlock(uint64_t obj) {
    static uint64_t list[256]; uint32_t count = 0, wheel = 0, count2 = 0, wheel2 = 0;
    if (rc_rd(obj + 0x840, &count, 4) || rc_rd(obj + 0x964, &wheel, 4) || !count || count > 256 || !wheel || wheel > count ||
        rc_rd(obj + 0x40, list, 8ull * count)) { lg("Radio inject: station list unreadable (count %u, wheel %u)", count, wheel); return -2; }
    uint32_t maxo = 0, wskip = 0, hskip = 0, found = 0, at = 0; uint64_t st = 0, as = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t a = 0; uint32_t h = 0, o = 0;
        if (!list[i] || rc_rd(list[i] + 0x368, &a, 8) || !a || rc_rd(a + 8, &h, 4)) { if (i < wheel) wskip++; else hskip++; continue; }
        if (h == RI_HASH) { if (!found++) { st = list[i]; as = a; at = i; } continue; }
        if (i >= wheel) continue;
        if (rc_rd(a + 0xC, &o, 4)) { wskip++; continue; }   /* an unread wheel order could put Custom in the middle */
        if (o > maxo && o < 1000000) maxo = o;
    }
    /* the wheel count and the list must be the ones just read: the game re-sorts the list when the count changes */
    if (rc_rd(obj + 0x840, &count2, 4) || rc_rd(obj + 0x964, &wheel2, 4) || count2 != count || wheel2 != wheel) {
        lg("Radio inject: station list changed while read (count %u -> %u, wheel %u -> %u)", count, count2, wheel, wheel2); return -2;
    }
    if (found > 1) { lg("Radio inject: %u stations carry hash %08x: not set up", found, RI_HASH); return -1; }
    if (wskip) { lg("Radio inject: %u of %u wheel entries unreadable (station %08x %s)", wskip, wheel, RI_HASH, st ? "found" : "not found"); return -2; }
    if (hskip && !st) { lg("Radio inject: station %08x not found, %u of %u hidden entries unreadable", RI_HASH, hskip, count - wheel); return -2; }
    if (hskip) lg("Radio inject: %u of %u hidden entries unreadable: left alone (station %08x found)", hskip, count - wheel, RI_HASH);
    if (!st) { lg("Radio inject: station %08x not in the list", RI_HASH); return -1; }
    lg("Radio inject: hidden station %08x at index %u (%s), station %llx asset %llx", RI_HASH, at, at < wheel ? "on the wheel" : "hidden",
       (unsigned long long)st, (unsigned long long)as);
    uint32_t fl = 0, ord = 0;
    if (rc_rd(as + 1, &fl, 4) || rc_rd(as + 0xC, &ord, 4)) { lg("Radio inject: station flags or order unreadable"); return -2; }
    uint32_t nfl = fl & ~RI_HIDDEN_LOCKED, nord = ord > maxo ? ord : maxo + 1000; uint8_t one = 1;
    int ro = nord != ord ? rc_wr(as + 0xC, &nord, 4) : 0;
    if (ro) { lg("Radio inject: order %u -> %u (wheel max %u) write failed rc %d: not set up, Custom stays hidden", ord, nord, maxo, ro); return -2; }
    int rf = nfl != fl ? rc_wr(as + 1, &nfl, 4) : 0;
    if (rf) { lg("Radio inject: order %u -> %u, flags %08x -> %08x write failed rc %d: not set up", ord, nord, fl, nfl, rf); return -2; }
    /* the game clears +0x978 once it has re-sorted, maybe before rc_wr reads it back (-2): only a failed write counts */
    int rl = rc_wr(obj + 0x978, &one, 1);
    lg("Radio inject: unlock order %u -> %u (wheel max %u), flags %08x -> %08x, list changed rc %d", ord, nord, maxo, fl, nfl, rl);
    if (rl == -1) { lg("Radio inject: list changed write failed: not set up"); return -2; }
    g_ri_ord = nord;
    /* Stereo (issue #160, by lowbit, PR #172): the station's settings name an effect (asset +0x2C; 139 of the 141 stations
       have none) that the game puts on the station's stereo submix each time the radio starts it, and that effect plays its
       left input on both sides: our right channel was lost after the wave player. No effect = stereo, like any game
       station. Only the known reference is cleared; anything else is left as it is. */
    uint32_t fx = 0, nofx = 0xFFFFFFFFu;
    g_ri_fx_known = 1;
    if (rc_rd(as + 0x2C, &fx, 4)) { lg("Radio inject: station effect unreadable: left alone (Custom may play mono)"); g_ri_fx_known = 0; }
    else if (fx == RI_FX_REF) {
        int r = rc_wr(as + 0x2C, &nofx, 4);
        lg(r ? "Radio inject: station effect %08x -> none FAILED rc %d: left as it is (Custom may play mono)" : "Radio inject: station effect %08x -> none (stereo) rc %d", fx, r);
        g_ri_fx = r ? fx : nofx;
    } else {
        if (fx != nofx) lg("Radio inject: station effect %08x is not the known one: left alone (Custom may play mono)", fx);
        g_ri_fx = fx;
    }
    g_ri_st = st;
    rc_cap_install();                                         /* name text of 0xFD094486 -> "Custom" when the wheel asks */
    return 0;
}
/* Inject mode, once a second (rc_tick, state 2): keep Custom on the wheel. The game recounts the wheel every frame
   (0x65B75C0: stations neither locked, flags & 0xC == 4, nor hidden, flags & 0x30 == 0x10). Its lock native 0x69EE940
   with the "random station" hash 0xEBE23568 picks rng % wheel count and can lock Custom, and a locked or hidden Custom
   leaves the wheel. The old check (state 2 below) looked for the clone, never there in inject mode, so it fired on any
   wheel of 22 (also when another station was locked: noise), never undid a lock on Custom (ri_unlock cleared only the
   hidden field), and missed a real rebuild of the station objects (0x4386350 frees them; the wheel stays 23 since the
   asset keeps our flags) while g_ri_st pointed at freed memory. Now: Custom's station gone from the list or no longer
   Custom's = set it up again (state 0, the 10 s wait for a stable list); hidden or locked = flags cleared at once. */
static int64_t g_kl_logged; static uint32_t g_kl_fixes, g_kl_other_wheel;   /* per game */
static void lv_hop_clear(void);
static void ri_keep_listed(uint64_t obj, uint32_t count, uint32_t wheel) {
    static uint64_t list[256];
    if (!g_ri_st || !obj || !count || count > 256 || rc_rd(obj + 0x40, list, 8ull * count)) return;
    int found = 0;
    for (uint32_t i = 0; i < count && !found; i++) found = list[i] == g_ri_st;
    uint64_t as = 0; uint32_t h = 0, fl = 0;
    if (!found || rc_rd(g_ri_st + 0x368, &as, 8) || !as || rc_rd(as + 8, &h, 4) || h != RI_HASH) {
        /* the address may already hold another station (0x4386350 frees all stations, the rebuild allocates them
           again): the stay and blank caves' station word and the inject cave's sound id must not point at it during
           the re-setup (ri_song and ri_tick do not run until Custom is back) */
        uint64_t no_st = 0;
        g_ri_target = 0xFFFF;
        int rb = phys_rw(g_base + RI_BLANK_ST, &no_st, 8, 1), rt = phys_rw(g_base + RADIO_STATE + 0x18, &g_ri_target, 4, 1);
        lg("Radio inject: Custom's station %llx is gone from the station list (count %u, wheel %u): setting it up again"
           " (station word cleared rc %d, target sound id cleared rc %d)", (unsigned long long)g_ri_st, count, wheel, rb, rt);
        g_rc_state = 0; g_rc_stable = 0; g_ri_st = 0; g_ri_stay = 0;
        lv_hop_clear();                  /* a live label hop's station was freed with the others */
        return;
    }
    if (rc_rd(as + 1, &fl, 4)) return;
    if ((fl & 0x30) == 0x10 || (fl & 0xC) == 4) {
        uint32_t nfl = fl & ~RI_HIDDEN_LOCKED; uint8_t one = 1;
        int r = rc_wr(as + 1, &nfl, 4) | rc_wr(obj + 0x978, &one, 1);
        g_kl_fixes++;
        if (now_ms() - g_kl_logged > 60000) {
            g_kl_logged = now_ms();
            lg("Radio inject: the game %s Custom (flags %08x -> %08x, wheel %u): back on the wheel rc %d, %u times so far",
               (fl & 0xC) == 4 ? "locked" : "hid", fl, nfl, wheel, r, g_kl_fixes);
            /* only the flags are put back here; ri_unlock also set the order (last on the wheel) and the effect (stereo):
               say so if something reloaded those too */
            uint32_t o = 0, fx = 0;
            if (!rc_rd(as + 0xC, &o, 4) && !rc_rd(as + 0x2C, &fx, 4) && (o != g_ri_ord || (g_ri_fx_known && fx != g_ri_fx)))
                lg("Radio inject: Custom's asset also changed: order %u (set %u), effect %08x (set %08x)", o, g_ri_ord, fx, g_ri_fx);
        }
        return;
    }
    if (wheel != g_kl_other_wheel) {          /* another station locked or hidden by the game: Custom is fine */
        if (g_kl_other_wheel) lg("Radio inject: the wheel has %u stations now (was %u), Custom is on it", wheel, g_kl_other_wheel);
        g_kl_other_wheel = wheel;
    }
}
static int ri_state_write(void) {             /* fields the payload owns; ring / positions stay */
    uint32_t ver = 0; phys_rw(g_base + RADIO_STATE + 0x2C, &ver, 4, 0);
    if (ver != RI_MAGIC) { static const uint8_t z[0x80]; if (phys_rw(g_base + RADIO_STATE, (void *)z, sizeof z, 1)) return -1; }
    float gn = 1.0f / 32768.0f; uint32_t m = RI_MAGIC;
    return phys_rw(g_base + RADIO_STATE, &g_ri_malloc, 8, 1) | phys_rw(g_base + RADIO_STATE + 0x18, &g_ri_target, 4, 1) |
           (ver != RI_MAGIC ? phys_rw(g_base + RADIO_STATE + 0x20, &gn, 4, 1) : 0) | phys_rw(g_base + RADIO_STATE + 0x2C, &m, 4, 1);
}
static void ri_other_version(const char *what) {
    lg("Radio inject: %s is in this game: off", what);
    notify("Another Leonida version is still in this game. Restart GTA VI to use this one.");
    g_ri = -1;
}
static void ri_install(void) {
    g_ri_hr = 0;
    static const char *const libs[] = { "libSceLibcInternal.sprx", "libc.prx", "libSceLibcInternal.prx" };
    uint32_t h = 0; intptr_t m = 0; const char *lib = "";
    for (int i = 0; i < 3 && !m; i++) if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) { m = kernel_dynlib_dlsym(g_pid, h, "malloc"); lib = libs[i]; }
    if (!m) { lg("Radio inject: malloc not found in the game: off"); g_ri = -1; return; }
    g_ri_malloc = (uint64_t)m;
    uint64_t slot = 0;
    enum rh in = rh_look(g_base, &slot);
    if (in == RH_OLDER) { ri_other_version("an older Leonida's radio"); return; }
    if (in == RH_CHANGED || in == RH_UNREAD) {
        lg("Radio inject: the wave player's function %x is %s (its slot holds %llx): off", RI_GENF,
           in == RH_UNREAD ? "not readable" : "not the game's: another mod or another game build", (unsigned long long)slot); g_ri = -1; return;
    }
    static uint8_t cave[RI_CAVE_LEN], cur[RI_CAVE_LEN];
    hexb(RI_CAVE_HEX, cave, RI_CAVE_LEN);
    if (phys_rw(g_base + RI_CAVE, cur, RI_CAVE_LEN, 0)) { lg("Radio inject: cave area unreadable: off"); g_ri = -1; return; }
    if (memcmp(cur, cave, RI_CAVE_LEN)) {
        if (in == RH_OURS) { ri_other_version("another Leonida's radio"); return; }   /* the jump is there, the code behind it is not this build's */
        for (int i = 0; i < RI_CAVE_LEN; i++) if (cur[i]) { lg("Radio inject: cave area 0x%x not free: off", RI_CAVE); g_ri = -1; return; }
        if (phys_rw(g_base + RI_CAVE, cave, RI_CAVE_LEN, 1) || phys_rw(g_base + RI_CAVE, cur, RI_CAVE_LEN, 0) || memcmp(cur, cave, RI_CAVE_LEN)) {
            lg("Radio inject: cave write failed: off"); g_ri = -1; return;
        }
    }
    if (ri_state_write()) { lg("Radio inject: state write failed: off"); g_ri = -1; return; }
    uint8_t now[sizeof RH_JUMP];
    uint64_t word = g_base + RI_GENF + RH_WORD;
    if (in == RH_GAME && (own_site_write(g_pid, word, RH_JUMP, sizeof RH_JUMP) || phys_rw(word, now, sizeof now, 0) || memcmp(now, RH_JUMP, sizeof now))) {
        lg("Radio inject: the jump in the wave player's function could not be written: off"); g_ri = -1; return;
    }
    g_ri = 1;
    lg("Radio inject: on (music through the game's own radio): malloc %llx (%s), jump at %x -> %x%s", (unsigned long long)m, lib,
       RI_GENF + RH_WORD + 1, RI_CAVE, in == RH_OURS ? ", there since an earlier run" : "");
    if (slot != g_base + RI_GENF) lg("Radio inject: another mod has the sound slot (%llx) and calls the game's function: both are heard", (unsigned long long)slot);
}
/* No song line under Custom (as in 1.9; user 2026-12-01: our song name is parked, RADIO-INJECT.md sec. 5). The game's
   "current track of a station" 0xF9C0B0 answers NULL (no track) for Custom: 37-byte cave RI_BLANK compares rdi with the
   unlocked station pointer (bss RI_BLANK_ST, written here) and otherwise chains to the notrack cave 0xE802170
   (Custom radio group: site 0xF9C0B0 -> 0xE802170). Verify callers in game. */
/* v2 (37 B, runs/radiomulti/blank2/blank2.asm): also NULL for the live label hop station (own RI_BLANK_HOP, 0 = none), so
   the hop never shows that station's own song title under Custom (flicker, console 2026-12-03) */
#define RI_BLANK_HOP 0xE802438u
#define RI_NOTRACK  0xE802170u          /* own memory block: a cave of the Custom radio group */
static const uint8_t NOTRACK_JMP[7] = { JMP5(NOTRACK_SITE, RI_NOTRACK), 0x90, 0x90 };
static int g_ri_blank;                        /* 0 not yet, 1 in, -1 off */
static void ri_song(void) {
    if (!g_ri_st) return;
    uint64_t cur = 0;
    if (!phys_rw(g_base + RI_BLANK_ST, &cur, 8, 0) && cur != g_ri_st) phys_rw(g_base + RI_BLANK_ST, &g_ri_st, 8, 1);   /* also after the bss clear */
    if (g_ri_blank) return;
    g_ri_blank = -1;
    uint8_t site[7], c[sizeof RI_BLANK_CODE];
    if (phys_rw(g_base + NOTRACK_SITE, site, 7, 0)) return;
    if (!memcmp(site, RI_BLANK_JMP, 7)) { g_ri_blank = 1; return; }
    if (memcmp(site, NOTRACK_JMP, 7)) { lg("Radio inject: track site is not the Custom radio jump: song line not blanked"); return; }
    if (phys_rw(g_base + RI_BLANK, c, sizeof c, 0)) return;
    if (memcmp(c, RI_BLANK_CODE, sizeof c)) {
        for (size_t i = 0; i < sizeof c; i++) if (c[i]) { lg("Radio inject: blank cave area not free: song line not blanked"); return; }
        if (phys_rw(g_base + RI_BLANK, (void *)RI_BLANK_CODE, sizeof c, 1) || phys_rw(g_base + RI_BLANK, c, sizeof c, 0) ||
            memcmp(c, RI_BLANK_CODE, sizeof c)) { lg("Radio inject: blank cave write failed"); return; }
    }
    if (phys_rw(g_base + NOTRACK_SITE, (void *)RI_BLANK_JMP, 7, 1)) { lg("Radio inject: track site write failed"); return; }
    g_ri_blank = 1;
    lg("Radio inject: no song line under Custom (site 0x%x -> 0x%x, station %llx)", NOTRACK_SITE, RI_BLANK, (unsigned long long)g_ri_st);
}
/* Custom stays on the vehicle radio (issues #253, #207; ShuaBlue on #250). The vehicle radio update 0x1183D30 asks the
   emitter every frame while it plays whether it must leave its station: vehicle emitter vtable slot 0x20 (RVA
   0xA2AD0B0) = 0x189CA20, true when the station is locked, hidden (player's vehicle) or its +0x64C is 0.0, and the car
   then retunes to wheel entry 0 in the same frame. The game zeroes Custom's +0x64C whenever the hidden station's own
   controller stops (ri_keep_playable), so a repair after the fact always came too late: 16 repairs in one session and
   a plane mission that kept switching away even with 50 ms polling. Cave RI_STAY (asm/ri_stay.asm) takes the slot,
   calls the original and turns its "leave" into "stay" for Custom's station (RI_BLANK_ST, kept by ri_song), counting
   each one at RI_STAY_CNT. Every other station gets the original answer. One 8-byte vtable write, refused when the
   slot holds anything else (other game build). */
#define RI_STAY      0xE802480u
#define RI_STAY_CNT  0xE8024B8u
static void ri_stay(void) {
    if (g_ri_stay || !g_ri_st) return;
    g_ri_stay = -1;
    uint64_t slot = 0, cave_va = g_base + RI_STAY;
    uint8_t c[sizeof RI_STAY_CODE];
    if (phys_rw(g_base + RI_STAY_SLOT, &slot, 8, 0) || (slot != g_base + RI_STAY_ORIG && slot != cave_va)) {
        lg("Radio inject: vehicle radio slot reads %llx (want %llx): other game build, Custom can still drop out",
           (unsigned long long)slot, (unsigned long long)(g_base + RI_STAY_ORIG)); return;
    }
    if (phys_rw(g_base + RI_STAY, c, sizeof c, 0)) return;
    if (memcmp(c, RI_STAY_CODE, sizeof c)) {
        for (size_t i = 0; i < sizeof c; i++) if (c[i]) { lg("Radio inject: stay cave area 0x%x not free: Custom can still drop out", RI_STAY); return; }
        if (phys_rw(g_base + RI_STAY, (void *)RI_STAY_CODE, sizeof c, 1) || phys_rw(g_base + RI_STAY, c, sizeof c, 0) ||
            memcmp(c, RI_STAY_CODE, sizeof c)) { lg("Radio inject: stay cave write failed"); return; }
    }
    if (slot != cave_va && (phys_rw(g_base + RI_STAY_SLOT, &cave_va, 8, 1) || phys_rw(g_base + RI_STAY_SLOT, &slot, 8, 0) ||
                            slot != cave_va)) { lg("Radio inject: vehicle radio slot write failed"); return; }
    g_ri_stay = 1;
    lg("Radio inject: vehicles keep Custom (slot 0x%x -> 0x%x)", RI_STAY_SLOT, RI_STAY);
}
#include "radio_label.h"
/* Custom's own picture in the radio wheel: made and handed to the game as every picture of ours (own_pic.h): 128 rows of 512 B, from RI_ICON_RGBA
   (ri_icon.h, made from one .rgba file by the Makefile) or a playlist's cover. */
#include "ri_icon.h"
/* Folders in Custom (issues #131 / #149, design B): the player writes /data/leonida-ee/radio/folders.txt (N, then
   k|songs|cover 0/1|name per folder) and covers/<k>.rgba (128x128 RGBA). There is ONE picture for all
   folders, with the current folder's cover (else the VI icon).
   L3 with the wheel open on Custom = next folder (rc_pad): its cover is written into that picture (ip_folder_changed). */
static int fic_ready(void) {                 /* folders.txt written by the player for this game */
    struct stat st;
    return g_player_t && !stat(RADIO_DIR "/folders.txt", &st) && st.st_mtime >= g_player_t;
}
static void fic_load(void) {                 /* folders.txt -> count, songs, cover flags; current = first with songs */
    FILE *f = fopen(RADIO_DIR "/folders.txt", "r"); char l[160]; int n = 0;
    g_fic_loaded = 1; memset(g_fic_name, 0, sizeof g_fic_name);
    g_fic_n = 1; g_fic_songs[0] = 1; g_fic_cover[0] = 0;
    if (f) {
        if (fgets(l, sizeof l, f)) n = atoi(l);
        if (n < 1) n = 1; if (n > FIC_MAX) n = FIC_MAX;
        for (int k = 0; k < n; k++) { g_fic_songs[k] = 0; g_fic_cover[k] = 0; }
        while (fgets(l, sizeof l, f)) {
            int k = -1, s = 0, c = 0;
            if (sscanf(l, "%d|%d|%d|", &k, &s, &c) == 3 && k >= 0 && k < n) {
                g_fic_songs[k] = s; g_fic_cover[k] = c;
                char *nm = strchr(l, '|'); if (nm) nm = strchr(nm + 1, '|'); if (nm) nm = strchr(nm + 1, '|');
                snprintf(g_fic_name[k], sizeof g_fic_name[k], "%s", nm ? nm + 1 : "");
                g_fic_name[k][strcspn(g_fic_name[k], "\r\n")] = 0;
            }
        }
        fclose(f);
        g_fic_n = n;
    }
    g_fold = 0; while (g_fold < g_fic_n - 1 && !g_fic_songs[g_fold]) g_fold++;
    /* last-folder.txt = the folder picked last time (by name, so added / removed folders don't shift it) */
    FILE *lf = g_fic_n > 1 ? fopen(RADIO_DIR "/last-folder.txt", "r") : NULL;
    if (lf) {
        char nm[64] = ""; if (fgets(nm, sizeof nm, lf)) nm[strcspn(nm, "\r\n")] = 0; fclose(lf);
        for (int k = 0; nm[0] && k < g_fic_n; k++)
            if (g_fic_songs[k] && !strcmp(nm, g_fic_name[k])) {
                if (k != g_fold) { char c[24]; snprintf(c, sizeof c, "folder %d", k); player_cmd(c); g_fold = k; }
                lg("Radio folders: last folder = folder %d", k); break;
            }
    }
    lg("Radio folders: %d folder(s), playing folder %d", g_fic_n, g_fold);
}
static const uint8_t *fic_pixels(int k) {     /* folder k's cover, else the VI icon */
    static uint8_t px[128 * 128 * 4];
    if (k >= 0 && k < g_fic_n && g_fic_cover[k]) {
        char p[128]; snprintf(p, sizeof p, RADIO_DIR "/covers/%d.rgba", k);
        FILE *f = fopen(p, "rb");
        if (f) { size_t r = fread(px, 1, sizeof px, f); fclose(f); if (r == sizeof px) return px; }
        lg("Radio folders: cover of folder %d unreadable: VI icon", k);
    }
    return RI_ICON_RGBA;
}
#include "ui_image.h"
#include "own_pic.h"
#include "custom_pic.h"
/* Station +0x64C is a per-station float, 1.0 on every station. The car radio's station check (emitter vt[0x20],
   0x189CA20) treats a station whose +0x64C is 0.0 as one to leave: while playing it, the radio picks the next station
   in the list (0x1183D30 near 0x1185B85), so Custom (the last wheel entry) falls back to the first one a moment after
   every pick. The game writes +0x64C only from an audio controller tied to one named station (start 0x3AC8F10 writes
   its value, stop 0x3AC8EC0 writes 0.0, both through 0x3AC8E20); the hidden station Custom reuses has one, and after
   it stops the station stays at 0.0 for the rest of the game (console 2026-12-10, after rest cycles: Custom 0.0, the
   other 140 stations 1.0; the wheel pick flipped back to station 13 in under a second, Custom stayed off air and the
   player's live broadcast skipped through the songs). Custom is our station: keep it playable. Since the stay cave
   (ri_stay) the car no longer leaves at 0.0, so this repair only keeps Custom's value at the 1.0 every other station
   has (0x1183D30 also hands it to the emitter's sound as variable 0xA6F24C99); its count says how often the game's
   controller stopped. */
#define ST_PLAYABLE 0x64Cu
static int64_t g_kp_logged; static uint32_t g_kp_repairs;   /* per game */
static void ri_keep_playable(void) {
    static const float one = 1.0f;
    int64_t logged = g_kp_logged; uint32_t repairs = g_kp_repairs;
    float v = 1.0f; uint64_t as = 0; uint32_t h = 0;
    if (!g_ri_st || rc_rd(g_ri_st + ST_PLAYABLE, &v, 4) || v > 0.0f) return;   /* the car leaves a station only at 0.0 */
    if (rc_rd(g_ri_st + 0x368, &as, 8) || !as || rc_rd(as + 8, &h, 4) || h != RI_HASH) return;   /* still Custom's station */
    int r = rc_wr(g_ri_st + ST_PLAYABLE, &one, 4);
    g_kp_repairs = ++repairs;
    if (now_ms() - logged > 60000) {
        g_kp_logged = now_ms();
        lg("Radio inject: Custom station +0x64C was %.3f (game's station controller): set to 1.0 rc %d, %u repairs so far", (double)v, r, repairs);
    }
}
/* Leave log, every 250 ms: the player's radio (radio +0xF68) went from Custom to another station in the same vehicle
   (+0xF98) with the radio wheel closed (g_rw_cb, rc_pad) at both reads: something other than the player retuned it.
   Names the new station and what the stay cave and the repairs saw, so a console test can tell a cause the stay cave
   does not cover (a script or mission retune: kept count unchanged) from one it does. Getting out (+0xF68 = 0) and
   wheel picks are not leaves. First 20 per game, then at most one line a minute. */
static uint64_t g_lw_prev, g_lw_prev_veh; static int g_lw_prev_open; static uint32_t g_lw_n; static int64_t g_lw_logged;   /* per game */
static void ri_watch_leave(void) {
    uint64_t ro = 0, cur = 0, veh = 0;
    if (!g_ri_st || rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro || rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0xF98, &veh, 8)) return;
    int open = g_rw_cb != 0 || g_rw_seen;     /* g_rw_seen: open at any 50 ms poll since the last read (a quick flick) */
    g_rw_seen = 0;
    if (g_lw_prev == g_ri_st && cur && cur != g_ri_st && veh == g_lw_prev_veh && !open && !g_lw_prev_open) {
        uint32_t n = ++g_lw_n;
        if (n <= 20 || now_ms() - g_lw_logged > 60000) {
            uint64_t as = 0; uint32_t h = 0, fl = 0, kept = 0; float v = -1.0f;
            g_lw_logged = now_ms();
            if (!rc_rd(cur + 0x368, &as, 8) && as) rc_rd(as + 8, &h, 4);
            as = 0;
            if (!rc_rd(g_ri_st + 0x368, &as, 8) && as) rc_rd(as + 1, &fl, 4);
            rc_rd(g_ri_st + ST_PLAYABLE, &v, 4);
            if (g_ri_stay == 1) phys_rw(g_base + RI_STAY_CNT, &kept, 4, 0);
            lg("Radio inject: the radio left Custom for station %08x, wheel closed (vehicle %llx, Custom +0x64C %.3f, flags %08x, "
               "vehicles kept Custom %u times, %u leaves this game)", h, (unsigned long long)veh, (double)v, fl, kept, n);
        }
    }
    g_lw_prev = cur; g_lw_prev_veh = veh; g_lw_prev_open = open;
}
/* Stall log, every 250 ms (issue #12: "the next song does not start, sometimes R2 / L2 help, sometimes only another
   station"). radio_stall.h decides; here the game's state is read. The cave's counters say which side stopped: no
   Custom player call at all (hits still) = the game renders no Custom audio, which no skip can change; calls that
   find the ring dry (under rising, frames still) = the player sends nothing. A stall counts from 1 s, only once
   Custom has played in this vehicle with the radio on (see radio_stall.h); its end gives the length. Read only. */
#include "radio_stall.h"
static struct rs_state g_sw;                  /* per game */
static void ri_watch_stall(void) {
    uint64_t ro = 0, cur = 0, veh = 0, em = 0; uint8_t on = 0, tf[2] = {0}; uint32_t c[7] = {0}, pos[2] = {0};
    if (!g_ri_st || rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro || rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0x1008, &on, 1) ||
        rc_rd(ro + 0xF98, &veh, 8) || rc_rd(ro + 0xF90, &em, 8) || rc_rd(g_base + UI_TIME_FLAGS, tf, 2) ||
        phys_rw(g_base + RADIO_STATE + 0x30, c, sizeof c, 0) || phys_rw(g_base + RADIO_STATE + 0x10, pos, sizeof pos, 0)) return;
    struct rs_poll p = { veh, on == 1 && em && !tf[1], veh && (cur == g_ri_st || (veh == g_rw_custom_veh && cur == g_rw_custom_cur)), c[1], c[2], c[6], now_ms() };
    int64_t start = g_sw.t; int kind = 0;
    switch (rs_step(&g_sw, &p, &kind)) {
    case RS_START:
        lg("Radio inject: Custom silent for 1 s after it played in this vehicle: %s (vehicle %llx%s, emitter %llx, queued %u "
           "frames, calls %u hits %u under %u blocks %u, %u stalls this game)", kind == 1 ? "the game renders no Custom audio" :
           "the player sends no music", (unsigned long long)veh, cur == g_ri_st ? "" : ", passenger", (unsigned long long)em,
           pos[0] - pos[1], c[0], c[1], c[2], c[6], g_sw.n);
        break;
    case RS_BACK: lg("Radio inject: Custom audio back after %lld ms (playing again)", (long long)(p.now - start)); break;
    case RS_GONE: lg("Radio inject: Custom audio back after %lld ms (radio off, tuned away, paused or out of the vehicle)", (long long)(p.now - start)); break;
    }
}
/* Custom's game track level (issue #12): the inject cave records the headroom of the wave player that carries Custom's
   music (RS +0x24, dB) and scales our block by 10^(h / 20), which cancels the 10^(-h / 20) the game's voice applies.
   A line whenever that headroom changes (a new game track with another value; none for 0 dB at the start). Read only. */
static void ri_watch_level(void) {
    uint32_t b = 0; float h;
    if (phys_rw(g_base + RADIO_STATE + 0x24, &b, 4, 0) || b == g_ri_hr) return;
    g_ri_hr = b; memcpy(&h, &b, 4);
    if (h >= -8.0f && h <= 8.0f) lg("Radio inject: Custom on a game track with headroom %.2f dB (game gain %.2f dB): our music scaled to cancel it", (double)h, (double)(0.0f - h));
    else lg("Radio inject: Custom on a game track with headroom bits %08x (outside -8..+8 dB): our music not changed", b);
}
/* every 250 ms while the Custom radio is set up; 1 = the music's way into the game is in */
static int ri_tick(void) {
    if (!g_ri) ri_install();
    if (g_ri != 1) return 0;
    uint32_t ver = 0;
    if (!phys_rw(g_base + RADIO_STATE + 0x2C, &ver, 4, 0) && ver != RI_MAGIC) { lg("Radio inject: state was cleared: written again"); ri_state_write(); }
    ri_song();
    ri_stay();
    if (!g_fic_loaded && fic_ready()) fic_load();   /* the folders: L3 switches them with or without the tab */
    if (g_tab_ready) ri_label();              /* name and label borrow the tab's text lookup site */
    if (g_own_gone) return 0;                 /* it saw the game close: nothing more through its page tables */
    ri_picture();
    if (g_own_gone) return 0;                 /* the same */
    uint16_t id = 0xFFFF;
    if (g_ri_st && !rc_rd(g_ri_st + 8, &id, 2) && id != g_ri_target) {   /* the station's sound id (it can change) */
        g_ri_target = id; phys_rw(g_base + RADIO_STATE + 0x18, &g_ri_target, 4, 1);
        lg("Radio inject: target = Custom (station %llx) sound id %u", (unsigned long long)g_ri_st, id);
    }
    ri_keep_playable();
    ri_watch_leave();
    ri_watch_stall();
    ri_watch_level();
    uint32_t calls = 0;
    if (!phys_rw(g_base + RADIO_STATE + 0x30, &calls, 4, 0)) check_ran("Custom radio", calls);
    {   static int64_t next;
        if (now_ms() >= next) {
            next = now_ms() + 60000;
            uint32_t c[7] = {0}; uint64_t ring = 0; phys_rw(g_base + RADIO_STATE + 0x30, c, 28, 0); phys_rw(g_base + RADIO_STATE + 8, &ring, 8, 0);
            uint32_t pos[2] = {0}, kept = 0; phys_rw(g_base + RADIO_STATE + 0x10, pos, 8, 0);
            if (g_ri_stay == 1) phys_rw(g_base + RI_STAY_CNT, &kept, 4, 0);
            lg("Radio inject: ring %llx w %u r %u target %u calls %u hits %u under %u allocs %u blocks %u, vehicles kept Custom %u times",
               (unsigned long long)ring, pos[0], pos[1], g_ri_target, c[0], c[1], c[2], c[3], c[6], kept);
        }
    }
    return 1;
}
static void rc_fast(void) {
    if (!g_game || g_rc_state != 2) return;
    rc_cap_poll();
    if (!ri_tick() || g_rc_play) return;      /* the player always plays, the game decides where it is heard */
    player_cmd("resume"); g_rc_play = 1;
    lg("Radio inject: player resume");
}
static void radio_new_game(void) {
    g_rv_last = -1;                                        /* the volume row starts empty, put the saved value back */
    g_rc_state = 0; g_rc_stable = 0; g_rc_obj = 0; g_rc_play = 0; g_rc_cap = 0; g_ri = 0; g_ri_target = 0xFFFF;
    g_ri_st = 0; g_ri_tries = 0; g_ri_fail_obj = 0; g_ri_fail_count = 0; g_ri_fail_wheel = 0; g_lw_prev = 0;
    g_lw_prev_veh = 0; g_lw_prev_open = 0; g_lw_n = 0; g_lw_logged = 0; g_kl_logged = 0; g_kl_fixes = 0;
    g_kl_other_wheel = 0; g_kp_logged = 0; g_kp_repairs = 0; g_rw_seen = 0; g_rw_mm_since = 0; g_rw_custom_veh = 0;
    g_rw_custom_cur = 0; g_rw_cb = 0; g_rw_note = 0; g_rw_nother = 0; g_rw_entry = -1; g_ri_blank = 0; g_ri_stay = 0;
    g_lbl_obj = 0; g_lbl_orig = 0; g_lbl_last[0] = 0; g_lbl_good = 0; g_lbl_lost = 0; g_lbl_rearms = 0;
    g_lbl_bad = 0; g_lbl_blips = 0; g_lbl_calls = 0; g_lbl_rearm_t = 0; g_lbl_live_t = 0; g_lbl_ran_t = 0;
    g_lbl_seen_t = 0; g_cu = 0; g_cu_said = NULL; g_cu_t = 0; g_ip_px = -2; g_fic_n = 1;
    g_fold = 0;
    g_fic_loaded = 0; memset(g_fic_name, 0, sizeof g_fic_name);   /* names from this game's folders.txt only */
    lv_reset(); memset(&g_sw, 0, sizeof g_sw); memset(g_rbm, 0, sizeof g_rbm); g_rbm_dirty = 1; g_lv_mute = 0xFFFF; g_lv_blankhop = 0;
}
static void radio_game_closed(void) {
    if (!g_player) return;
    if (g_player == PLAYER_OTHER) player_cmd("pause");     /* it does not know "detach" */
    else player_cmd("detach");
    lg("Radio: game closed: the player is told and stays for the next one");
    g_player = PLAYER_NONE;
}
static int radio_label_live(void) { return g_rc_state == 2 && g_ri == 1; }
#endif
