/* Custom radio: everything the payload does for it while the game runs. Included by vipatch.c. */
#ifndef LEONIDA_RADIO_RUNTIME_H
#define LEONIDA_RADIO_RUNTIME_H

/* ---- Radio (RADIO-SYSTEM.md sections 6-8, design v2: no skip cave, no silent mode).
   vi-radio.elf (player) and radiocustom.elf (Custom station "add") are built in byte-identical and started as their own
   processes through the loader on 127.0.0.1:9021. Patch group "Custom radio" = the retune gate bypass (gate.asm): the
   clone is tuned without a physical slot, so the game plays it silent. Driver (main thread only):
   once the radio list is stable -> radiocustom "add"; when custom.log shows the station added:
   D1 clone +0x624 = -1 (add copies the template's slot), D5 UI table entry for 0xF60CF1EA (name + icon = the template's),
   then D3 every 250 ms: in a vehicle, its radio on and tuned to Custom -> player resume, else pause. */
#include "vi_radio_elf.h"
#include "radiocustom_elf.h"
#include "radio/game_data.h"
#define RC_LOG    RADIO_DIR "/custom.log"
#define RC_HASH   0xF60CF1EAu        /* joaat("vip_radio_custom"); names table answers it with "Custom" */
#include "radio_scan.h"             /* #204: root + first-level album folders, same places the player scans */
static int music_present(void) {
    if (dir_has_music(RADIO_DIR)) return 1;
    for (int u = 0; u < 8; u++) { char p[32]; snprintf(p, sizeof p, "/mnt/usb%d/radio", u); if (dir_has_music(p)) return 1; }
    if (dir_has_music("/mnt/ext0/radio")) return 1;
    return 0;
}
static uint32_t fnv32(const unsigned char *b, unsigned n) { uint32_t h = 2166136261u; for (unsigned i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; } return h; }
static int to_loader(const unsigned char *b, unsigned n, const char *what) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9021); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a)) { lg("Radio: loader 127.0.0.1:9021 not reachable, %s not started", what); if (s >= 0) close(s); return -1; }
    size_t off = 0;
    while (off < n) { ssize_t k = write(s, b + off, n - off); if (k <= 0) break; off += (size_t)k; }
    close(s);
    lg("Radio: %s sent to the loader (%u of %u bytes, fnv1a32 %08x = the unmodified file, see build output)", what, (unsigned)off, n, fnv32(b, n));
    return off == n ? 0 : -1;
}
static int player_running(void) {           /* the player holds UDP 127.0.0.1:9118 */
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9118); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int busy = bind(s, (struct sockaddr *)&a, sizeof a) != 0;
    close(s); return busy;
}
/* Radio Volume row (LEONIDA > Radio, row 10): 0..10 = 0..100 % of the player's own stream (vi-radio.elf "vol N",
   pkt 5 to its audio service). Not the game or the PS5 system volume. Default 10 (100 %, RADVOL_DEF; the player's own default is 70).
   Saved in radiovol.txt; written into radio.txt before the player starts, so it starts at that level with no notification. */
#define RADVOL_FILE DIR_ "/radiovol.txt"
#define RADVOL_DEF  10u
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
    if (!had) {                              /* same text the player writes when the file is missing, our volume */
        o = (size_t)snprintf(out, sizeof out, "# Leonida Enhanced radio. Put music (mp3 / flac / wav / ogg) in /data/leonida-ee/radio/ or USB:/radio/\n"
            "# mode=car: only in vehicles (pauses on foot), mode=always: everywhere\nmode=car\nshuffle=1\nvolume=%d\n"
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
static time_t g_player_t;                   /* when this payload last sent the player (it writes folders.txt after its scan) */
static void player_start(void) {
    if (!radio_wanted()) { lg("Radio: Custom radio is off (settings.txt Custom radio=0): player not started"); return; }
    mkdir(RADIO_DIR, 0777);
    if (player_running()) { lg("Radio: player already running"); if (!g_player_t) g_player_t = 1; return; }   /* its folders.txt stands */
    if (!music_present()) { lg("Radio: no music in " RADIO_DIR " or USB:/radio or /mnt/ext0/radio, player not started"); return; }
    radio_txt_volume((int)radvol_saved() * 10);
    if (!to_loader(vi_radio_elf, vi_radio_elf_len, "vi-radio.elf (player, starts Off)")) g_player_t = time(NULL);
}
static void player_cmd(const char *cmd);
/* game start: "stop" to the running player (it leaves its loop on C_STOP and its main returns = the process ends, lock
   port 9118 free), wait up to 2 s, then start the embedded player again: it rescans /data/leonida-ee/radio + USB:/radio
   (new songs / USB sticks) and starts paused. */
static void player_restart(void) {
    if (player_running()) {
        player_cmd("stop");
        int64_t t = now_ms();
        while (player_running() && now_ms() - t < 2000) usleep(50000);
        lg("Radio: player %s after stop (%lld ms)", player_running() ? "STILL running" : "ended", (long long)(now_ms() - t));
    }
    player_start();
}
static void player_cmd(const char *cmd) {   /* UDP 127.0.0.1:9112 */
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return;
    struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9112); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(s, cmd, strlen(cmd), 0, (struct sockaddr *)&a, sizeof a); close(s);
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
    /* guard (user 2026-12-03): a button press moves the row by 1. A jump (e.g. 7 -> 0, the game resetting the row) or 0 is
       not the player's choice: put the last value back. Lowest real value is 1 (10 %). Polled every 50 ms (game loop):
       polled once a second, quick presses (6 -> 10) looked like a jump and were put back (#278). */
    if (v == 0 || (int)v - g_rv_last > 1 || g_rv_last - (int)v > 1) {
        uint32_t keep = (uint32_t)g_rv_last;
        phys_rw(g_base + OWNTOG_VAL_10, &keep, 4, 1);
        lg("Radio Volume row: ignored %u (was %d: %s), kept %u", v, g_rv_last, v == 0 ? "0 not allowed" : "jump, not one step", keep);
        return;
    }
    g_rv_last = (int)v; radvol_save(v); radio_txt_volume((int)v * 10);
    char c[16]; snprintf(c, sizeof c, "vol %u", v * 10);
    int run = player_running();
    if (run) player_cmd(c);                   /* the player shows its own "volume N" notification */
    else notify("Radio volume %u%%", v * 10);
    lg("Radio Volume row: set %u (%u %%)%s", v, v * 10, run ? ", sent to the player" : ", player not running (radio.txt only)");
}
static long file_size(const char *p) { struct stat st; return stat(p, &st) ? 0 : (long)st.st_size; }
static int rc_rd(uint64_t a, void *v, size_t n) { return proc_rw(g_pid, a, v, n, 0); }
static int rc_wr(uint64_t a, const void *v, size_t n) {
    uint8_t chk[0x18];
    if (proc_rw(g_pid, a, (void *)v, n, 1)) return -1;
    if (n <= sizeof chk && (rc_rd(a, chk, n) || memcmp(chk, v, n))) return -2;
    return 0;
}
static int g_rc_state, g_rc_stable, g_rc_play; static long g_rc_off; static int64_t g_rc_t; static uint64_t g_rc_obj;
static void rc_launch(const char *cmd) {
    FILE *f = fopen(RADIO_DIR "/custom.txt", "w");
    if (!f) { lg("Radio: cannot write custom.txt"); g_rc_state = -1; return; }
    fprintf(f, "%s\n", cmd); fclose(f);
    g_rc_off = file_size(RC_LOG); g_rc_t = now_ms();
    char w[64]; snprintf(w, sizeof w, "radiocustom.elf (%s)", cmd);
    if (to_loader(radiocustom_elf, radiocustom_elf_len, w)) g_rc_state = -1;
}
static char *rc_log_part(void) {              /* custom.log written since the launch */
    static char b[16384]; b[0] = 0;
    FILE *f = fopen(RC_LOG, "r"); if (!f) return b;
    if (!fseek(f, g_rc_off, SEEK_SET)) { size_t n = fread(b, 1, sizeof b - 1, f); b[n] = 0; }
    fclose(f); return b;
}
/* D5 (RADIO-SYSTEM.md sec. 9): the UI table [obj+0x8] (24 x 0x18 B {hash, UI key, icon key, ..}) has no spare room.
   Repurpose the entry of the non-wheel station 0xFD094486: +0 = RC_HASH, +4 = 0xFD094486 kept (the game's own text object,
   whose string the name capture overwrites with "Custom"), +8 = 0 (no icon).
   Skipped if not found or if that station is on the wheel now. Logged before / after. */
static void rc_ui_entry(uint64_t obj, uint32_t tpl_hash) {
    (void)tpl_hash;
    uint64_t tab = 0; uint16_t cnt = 0; uint32_t wheel = 0;
    rc_rd(obj + 0x8, &tab, 8); rc_rd(obj + 0x10, &cnt, 2); rc_rd(obj + 0x964, &wheel, 4);
    lg("Radio: UI table %llx count %u", (unsigned long long)tab, cnt);
    if (!tab || !cnt || cnt > 64 || wheel > 64) { lg("Radio: UI table / wheel not as expected: name entry skipped"); return; }
    static uint8_t t[64 * 0x18]; static uint64_t list[64];
    if (rc_rd(tab, t, (size_t)cnt * 0x18) || rc_rd(obj + 0x40, list, 8ull * wheel)) { lg("Radio: UI table unreadable: name entry skipped"); return; }
    for (uint32_t i = 0; i < wheel; i++) {
        uint64_t as = 0; uint32_t h = 0;
        if (list[i] && !rc_rd(list[i] + 0x368, &as, 8) && as && !rc_rd(as + 8, &h, 4) && h == 0xFD094486u) {
            lg("Radio: station fd094486 is on the wheel now (index %u): name entry skipped", i); return;
        }
    }
    for (int i = 0; i < cnt; i++) {
        uint32_t h; memcpy(&h, t + i * 0x18, 4);
        if (h == RC_HASH) { lg("Radio: UI table already has Custom (index %d)", i); return; }
    }
    for (int i = 0; i < cnt; i++) {
        uint32_t h; memcpy(&h, t + i * 0x18, 4);
        if (h != 0xFD094486u) continue;
        char hx[0x18 * 2 + 1];
        for (int k = 0; k < 0x18; k++) snprintf(hx + 2 * k, 3, "%02x", t[i * 0x18 + k]);
        lg("Radio: UI entry %d before: %s", i, hx);
        uint32_t ne[4] = { RC_HASH, 0xFD094486u, 0, 0 };    /* v4 (sec. 13): real key kept, icon key +8 = 0 (empty box) */
        int r = rc_wr(tab + (uint64_t)i * 0x18, ne, 16);
        uint8_t now[0x18] = {0}; rc_rd(tab + (uint64_t)i * 0x18, now, 0x18);
        for (int k = 0; k < 0x18; k++) snprintf(hx + 2 * k, 3, "%02x", now[k]);
        lg("Radio: UI entry %d after:  %s (rc %d)", i, hx, r);
        return;
    }
    lg("Radio: UI entry fd094486 not found: name entry skipped");
}
/* Name (RADIO-SYSTEM.md sec. 11-13, live-proven capture): the wheel only works with real game text objects. After the
   UI entry write, a one-shot capture cave (runs\radiosys\capture2.asm, 179 B at CAP_CAVE) is chained in front of the
   payload names cave: site 0x1E19C40. When the wheel asks key 0xFD094486, the cave
   runs the original lookup and stores the object ptr (0xE6E3180), a hit count (0xE6E3188) and a copy (0xE6E3190).
   v2: the cave itself writes "Custom\0" into that object's string right away (same checks: vtable GAME_TEXT_VTABLE, >= 7
   chars; counter 0xE6E318C), so the first wheel view already reads "Custom". rc_fast (250 ms) then re-checks (or writes
   it if the cave did not) and takes the capture off the site. Other keys go to the names cave as before. */
#define CAP_RES   0xE6E3180u
static const char CAP_HEX[] = "81fe864409fd7405e9f36401004883ec08e8900000004883c408ff05680eeeff488905590eeeff4885c07479515231c9488b140850488d05540eeeff488914085883c10883f93072e7488b1031c950488b040a52488d15650eeeff4889040a5a5883c10883f94072e5488d0da01ab1fb483908752e488b50084885d2742531c9803c0a00741dffc183f90772f3c7024375737466c742046f6dc6420600ff05e90deeff5a59c3554889e541574156e9957861f3";
static int g_rc_cap;                          /* 0 off, 1 waiting for the wheel, 2 done */
static int rc_cap_reuse(void);
static void rc_cap_install(void) {
    uint8_t cave[179], cur[179]; int capture, icon;
    if (g_rc_cap == 1) return;                /* still waiting for the wheel */
    if (!g_tab_ready) {                       /* the capture chains to the tab's names jump: without the tab, no name */
        static int64_t said;
        if (now_ms() - said > 60000) { said = now_ms(); lg("Radio: the LEONIDA tab is not in this game: Custom plays without its name and song line"); }
        return;
    }
    if (rc_cap_reuse()) return;
    hexb(CAP_HEX, cave, sizeof cave);
    if (names_site_read(g_base, &capture, &icon)) { lg("Radio: names site is not the payload names jump: name capture skipped"); return; }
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
    names_site_capture(g_base, 0);                /* off the site first (the icon hook may still have it) */
    g_rc_cap = 2;
    uint64_t vt = 0, str = 0; char old[64] = {0};
    if (!obj || rc_rd(obj, &vt, 8) || rc_rd(obj + 8, &str, 8) || !str || rc_rd(str, old, sizeof old - 1)) {
        lg("Radio: name capture: object %llx unreadable (hits %u), site restored", (unsigned long long)obj, hits); return;
    }
    size_t n = strnlen(old, sizeof old - 1);
    lg("Radio: name capture: object %llx vtable %llx string %llx \"%s\" (hits %u), site restored", (unsigned long long)obj,
       (unsigned long long)vt, (unsigned long long)str, old, hits);
    if (vt != g_base + GAME_TEXT_VTABLE) { lg("Radio: name capture: not the expected text class: not written"); return; }
    if (!strncmp(old, "Custom", 7)) { lg("Radio: name text already \"Custom\""); return; }
    if (n < 7) { lg("Radio: name text too short (%u): not written", (unsigned)n); return; }
    static const char nw[7] = { 'C', 'u', 's', 't', 'o', 'm', 0 };
    lg("Radio: name text -> \"Custom\" rc %d", rc_wr(str, nw, 7));
}
/* after "Custom station added" in custom.log: D1 + D5 */
static void rc_after_add(const char *part) {
    uint64_t obj = 0; rc_rd(g_base + RADIO_OBJECT, &obj, 8);
    uint32_t tpl_hash = 0; const char *p = strstr(part, "name hash ");   /* "template list[i] .. (N bytes, name hash xxxxxxxx)" */
    if (p) tpl_hash = (uint32_t)strtoul(p + 10, NULL, 16);
    uint32_t m1 = 0xFFFFFFFFu, was = 0;
    phys_rw(g_base + RADIO_CLONE + 0x624, &was, 4, 0);
    int r = phys_rw(g_base + RADIO_CLONE + 0x624, &m1, 4, 1);
    lg("Radio: D1 clone +0x624 %08x -> ffffffff (no physical slot) rc %d", was, r);
    if (obj && tpl_hash) { rc_ui_entry(obj, tpl_hash); rc_cap_install(); }
    else lg("Radio: no radio object / template hash in custom.log: name entry skipped");
}
static int ri_wanted(void); static int ri_unlock(uint64_t obj); static void ri_keep_listed(uint64_t obj, uint32_t count, uint32_t wheel);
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
            if (g_game && next && !phys_rw(g_base + 0xE6E2F3Cu, &r, 4, 0) && !phys_rw(g_base + 0xE6E2F50u, &n, 4, 0))
                lg("Radio: guards: random pick %u, next-skip %u", r, n);
            next = now_ms() + 30000;
        }
    }
    if (g_own_pending) return;               /* its caves live in the own memory block: made first */
    if (!g_own) { if (g_rc_state >= 0) { lg("Radio: own memory block not in the game: Custom radio off this game"); g_rc_state = -1; } return; }
    if (g_rc_state < 0) return;
    uint64_t obj = 0; uint32_t count = 0, wheel = 0; uint64_t ped = 0;
    rc_rd(g_base + RADIO_OBJECT, &obj, 8);
    if (obj) { rc_rd(obj + 0x840, &count, 4); rc_rd(obj + 0x964, &wheel, 4); }
    if (g_rc_state == 2) {                   /* re-run when the radio list was rebuilt without Custom */
        if (ri_wanted()) { ri_keep_listed(obj, count, wheel); return; }
        static uint64_t list[256]; int found = 0;
        if (obj && count >= 1 && count <= 255 && !rc_rd(obj + 0x40, list, 8ull * count))
            for (uint32_t i = 0; i < count; i++) if (list[i] == g_base + RADIO_CLONE) { found = 1; break; }
        if (!found && obj && count == 141 && wheel == 22) { lg("Radio: radio list rebuilt without Custom: setting it up again"); g_rc_state = 0; g_rc_stable = 0; }
        return;
    }
    if (g_rc_state == 0) {                   /* wait: radio list built and stable for 10 s (read only) */
        {   /* hot swap: the payload attached to a game that already has Custom in its list -> no re-add */
            static uint64_t list[256]; int found = 0;
            if (obj && count >= 1 && count <= 255 && !rc_rd(obj + 0x40, list, 8ull * count))
                for (uint32_t i = 0; i < count; i++) if (list[i] == g_base + RADIO_CLONE) { found = 1; break; }
            if (found) {
                lg("Radio: Custom already in the station list (count %u, wheel %u): no add, name capture + player control", count, wheel);
                rc_ui_entry(obj, 0); rc_cap_install();
                g_rc_state = 2; g_rc_play = 0;
                return;
            }
        }
        rc_rd(g_base + RADIO_PED, &ped, 8);
        /* inject mode: any list that stayed the same (count and wheel) for 10 s; ri_unlock finds the hidden station by
           its hash. The exact 141 / 22 (or 23 with Custom already unlocked) would never start Custom in a game where the
           story has unlocked another station (The Vault starts locked; 117 of the 141 are hidden). The clone mode keeps
           its exact check. */
        static uint32_t last_count, last_wheel;
        int same = count == last_count && wheel == last_wheel;
        last_count = count; last_wheel = wheel;
        int ready = ri_wanted() ? count >= 1 && count <= 256 && wheel >= 1 && wheel <= count && same : count == 141 && wheel == 22;
        if (!obj || !ready || !ped || obj != g_rc_obj) { g_rc_obj = obj; g_rc_stable = 0; return; }
        if (ri_wanted() && g_ri_fail_count && obj == g_ri_fail_obj && count == g_ri_fail_count && wheel == g_ri_fail_wheel)
            return;                          /* the list a setup already failed on: wait until it changes */
        if (++g_rc_stable < 10) return;
        if (!music_present()) {
            lg("Radio: no music, Custom station not added");
            notify("Custom radio: no music found. Put MP3, FLAC, OGG or WAV files in " RADIO_DIR " (or a radio folder on "
                   "USB or extended storage), then start GTA VI again.");
            g_rc_state = -1; return;
        }
        if (ri_wanted()) {
            lg("Radio: radio list stable (%u / %u): inject mode, hidden station unlock (no clone)", count, wheel);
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
            return;
        }
        lg("Radio: radio list stable (141 / 22): radiocustom add");
        g_rc_state = 1; rc_launch("add");
        return;
    }
    const char *part = rc_log_part();        /* state 1: add runs */
    if (strstr(part, "Custom station added")) { lg("Radio: add reports Custom added"); rc_after_add(part); g_rc_state = 2; g_rc_play = 0; }
    else if (strstr(part, "done rc ")) { lg("Radio: add ended without adding Custom (see custom.log): not set up this game"); g_rc_state = -1; }
    else if (now_ms() - g_rc_t > 180000) { lg("Radio: add gave no result in 180 s (see custom.log): not set up this game"); g_rc_state = -1; }
}
/* Radio combo (user 2026-12-01): while our music plays (D3 true), L3 + D-pad Right = next song, L3 + D-pad Left = previous
   song. Pad 0 = eboot + 0xDF7FCB0, held bits u32 +0x30: L3 0x200, Right 0x2000, Left 0x8000 (check on 01.003.001).
   Polled every 50 ms by game_loop while playing; acts on the press edge. Read only. */
#define PAD0_HELD 0xDF7FCE0u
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
#define RVA_TIMEFLAGS 0xAD0E3DCu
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
#define RW_CB_VT      0xA24A5E8u              /* vtable of a callback entry */
#define RW_CB_FN      0x0010A7B8u             /* wheel script reference (01.002.001: 0x0010A92E); console 2026-12-21: the
                                                 radio wheel's only callback, none in the weapon wheel */
#define SCR_HEAPS     0xAB193F8u              /* the three script heap contexts */
#define SCR_DELEGATE  0xA209120u              /* type descriptor of a script delegate */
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
static int wheel_custom_entry(void);
static int wheel_on_custom(int need_tuned) {   /* need_tuned: [radio+0xF68] must be Custom too (live label hop only) */
    uint8_t tf[2] = {0}, on = 0; uint64_t ro = 0, cur = 0, em = 0;
    if (!g_ri_st || rc_rd(g_base + RVA_TIMEFLAGS, tf, 2) || !(tf[0] & 0x04) || tf[1] || rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro ||
        !radio_wheel_open(ro)) { g_rw_entry = -1; g_rw_cb = 0; g_rw_mm_since = 0; return 0; }
    g_rw_seen = 1;
    int hl = wheel_custom_entry();            /* every poll while open: it follows the wheel's events */
    if (rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0xF90, &em, 8) || rc_rd(ro + 0x1008, &on, 1)) return 0;
    if (!hl) g_rw_custom_veh = 0;
    if (!hl || on != 1 || !em) { g_rw_mm_since = 0; return 0; }
    /* the passenger seat: only when the mismatch holds for 150 ms, so a driver scrolling past Custom (the wheel retunes
       a moment after the highlight moves) does not use up the once-per-game line or count as a passenger */
    if (cur == g_ri_st) { g_rw_mm_since = 0; g_rw_custom_veh = 0; }
    else if (!g_rw_mm_since) g_rw_mm_since = now_ms();
    else if (now_ms() - g_rw_mm_since >= 150) {
        if (rc_rd(ro + 0xF98, &g_rw_custom_veh, 8)) g_rw_custom_veh = 0;
        g_rw_custom_cur = cur;
        if (!(g_rw_note & 4)) {
            g_rw_note |= 4;
            lg("Radio: wheel on Custom with the radio tuned to %llx for 150 ms (vehicle %llx; passenger seat?): R2 / L2 still skip",
               (unsigned long long)cur, (unsigned long long)g_rw_custom_veh);
        }
    }
    return !need_tuned || cur == g_ri_st;
}
/* folders in Custom (issues #131 / #149): state shared by rc_pad and the icon code below */
#define FIC_MAX RADIO_MAX_FOLDERS
static int g_fic_n = 1, g_fic_songs[FIC_MAX], g_fic_cover[FIC_MAX], g_fold;
static int g_ip_px;                        /* folder whose pixels the picture holds; -1 = an earlier payload's, not known */
static char g_fic_name[FIC_MAX][64];       /* folder names from folders.txt (station.txt, else the folder): wheel label, last-folder.txt */
static int g_fic_loaded;                   /* folders.txt read this game (the label needs it, also without the icon) */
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
    int open = wheel_on_custom(0);            /* the radio wheel itself, not the weapon wheel (#174) */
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
/* Radio inject (RADIO-INJECT.md), default when Custom radio is on (tv.txt = old TV path): our songs through the game's own wave
   player. Cave radioinject/ri.c (RI_CAVE_LEN B at RI_CAVE) = slot 0 of the wave player vtable (RVA 0xA2F1688, original
   GenerateFrame 0x5CC5E0). State bss RADIO_STATE (struct RS in ri.c): +0 game malloc, +0x18 target station sound id,
   +0x20 gain, +0x24 headroom of Custom's game track, +0x2C "IRAD". The player (vi-radio.elf, inject mode) fills the ring
   the cave allocates.
   T1 (console-proven 2026-12-01): any car station. T2: Custom = the real hidden station 0xFD094486 ("Thrillbilly", list
   index 40) unlocked onto the wheel (asset +0x1 flags &= ~0x30, asset +0xC order = last, radio +0x978 = 1 list changed);
   target = its sound id (station +0x8, 52 live). No radiocustom clone in this mode. */
#include "ri_cave.h"
#define RI_CAVE  0xE802600u     /* own memory block */
#define RI_BLANK_ST 0xE6E2E78u   /* station word of the blank and stay caves (ri_song keeps it) */
#define RI_VT    0xA2F1688u
#define RI_GENF  0x5CC5E0u
#define RI_MAGIC 0x44415249u
static int g_ri;                              /* 0 not yet, 1 installed, -1 off / failed (this game) */
static uint32_t g_ri_hr;                      /* this game: headroom bits of Custom's game track last logged */
static int g_ri_stay;                         /* stay cave (ri_stay): 0 not yet, 1 in, -1 off (this game) */
static uint64_t g_ri_malloc;
static uint32_t g_ri_target = 0xFFFF;
static uint64_t g_ri_st;                      /* the unlocked hidden station (T2) */
static uint32_t g_ri_ord, g_ri_fx;            /* asset +0xC order and +0x2C effect as ri_unlock left them */
static int g_ri_fx_known;                     /* 0: the effect could not be read, so g_ri_fx says nothing */
static uint64_t g_ri_iconkey;                 /* Custom's wheel icon key (the donor's), 0 = none */
#define RI_HASH 0xFD094486u
#define RI_HIDDEN_LOCKED 0x3Cu                    /* station asset flags: field 2 hidden (0x30), field 1 locked (0x0C) */
#define RI_ICON_DONOR 0x914C61B6u                 /* hidden station whose wheel icon Custom borrows (lowbit's choice) */
#define RI_FX_REF 0x0020283Cu                     /* the hidden station's effect reference (asset +0x2C), 01.002.001 */
static int ri_wanted(void) { return access(RADIO_DIR "/tv.txt", F_OK) != 0; }   /* default; tv.txt = old ShellUI TV path */
/* T2: unlock the hidden station onto the wheel; UI entry icon key cleared (empty box), name via the capture ("Custom").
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
    /* UI entry of the station ([obj+8], 0x18 B {hash, text key, u64 icon keys, ..}): icon keys +8 = the donor station's
       (RI_ICON_DONOR, a station that is not on the wheel), else 0 = empty box. Idea from lowbit's viradio (PR #122). */
    uint64_t tab = 0; uint16_t cnt = 0; int ci = -1; uint64_t dk = 0;
    rc_rd(obj + 0x8, &tab, 8); rc_rd(obj + 0x10, &cnt, 2);
    for (int i = 0; tab && i < cnt && i < 64; i++) {
        uint32_t h = 0;
        if (rc_rd(tab + (uint64_t)i * 0x18, &h, 4)) continue;
        if (h == RI_HASH) ci = i;
        else if (h == RI_ICON_DONOR) rc_rd(tab + (uint64_t)i * 0x18 + 8, &dk, 8);
    }
    for (uint32_t i = 0; dk && i < wheel && i < count; i++) {   /* the donor must not be on the wheel itself */
        uint64_t a = 0; uint32_t h = 0;
        if (list[i] && !rc_rd(list[i] + 0x368, &a, 8) && a && !rc_rd(a + 8, &h, 4) && h == RI_ICON_DONOR) { dk = 0; lg("Radio inject: icon donor %08x is on the wheel: no icon", RI_ICON_DONOR); }
    }
    if (ci >= 0) {
        uint64_t ik = 0; rc_rd(tab + (uint64_t)ci * 0x18 + 8, &ik, 8);
        g_ri_iconkey = dk;
        lg("Radio inject: UI entry %d icon key %llx -> %llx (donor %08x) rc %d", ci, (unsigned long long)ik, (unsigned long long)dk,
           RI_ICON_DONOR, ik != dk ? rc_wr(tab + (uint64_t)ci * 0x18 + 8, &dk, 8) : 0);
    }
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
static void ri_install(void) {
    g_ri_hr = 0;
    if (!ri_wanted()) { g_ri = -1; return; }
    static const char *const libs[] = { "libSceLibcInternal.sprx", "libc.prx", "libSceLibcInternal.prx" };
    uint32_t h = 0; intptr_t m = 0; const char *lib = "";
    for (int i = 0; i < 3 && !m; i++) if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) { m = kernel_dynlib_dlsym(g_pid, h, "malloc"); lib = libs[i]; }
    if (!m) { lg("Radio inject: malloc not found in the game: off"); g_ri = -1; return; }
    g_ri_malloc = (uint64_t)m;
    uint64_t slot = 0, cave_va = g_base + RI_CAVE;
    if (phys_rw(g_base + RI_VT, &slot, 8, 0) || (slot != g_base + RI_GENF && slot != cave_va)) {
        lg("Radio inject: wave player slot reads %llx (want %llx): other game build, off", (unsigned long long)slot,
           (unsigned long long)(g_base + RI_GENF)); g_ri = -1; return;
    }
    static uint8_t cave[RI_CAVE_LEN], cur[RI_CAVE_LEN];
    hexb(RI_CAVE_HEX, cave, RI_CAVE_LEN);
    if (phys_rw(g_base + RI_CAVE, cur, RI_CAVE_LEN, 0)) { lg("Radio inject: cave area unreadable: off"); g_ri = -1; return; }
    if (memcmp(cur, cave, RI_CAVE_LEN)) {
        for (int i = 0; i < RI_CAVE_LEN; i++) if (cur[i]) { lg("Radio inject: cave area 0x%x not free: off", RI_CAVE); g_ri = -1; return; }
        if (phys_rw(g_base + RI_CAVE, cave, RI_CAVE_LEN, 1) || phys_rw(g_base + RI_CAVE, cur, RI_CAVE_LEN, 0) || memcmp(cur, cave, RI_CAVE_LEN)) {
            lg("Radio inject: cave write failed: off"); g_ri = -1; return;
        }
    }
    if (ri_state_write()) { lg("Radio inject: state write failed: off"); g_ri = -1; return; }
    if (slot != cave_va && (phys_rw(g_base + RI_VT, &cave_va, 8, 1) || phys_rw(g_base + RI_VT, &slot, 8, 0) || slot != cave_va)) {
        lg("Radio inject: wave player slot write failed: off"); g_ri = -1; return;
    }
    g_ri = 1;
    lg("Radio inject: on (music through the game's own radio): malloc %llx (%s), cave %llx in wave player slot %llx",
       (unsigned long long)m, lib, (unsigned long long)cave_va, (unsigned long long)(g_base + RI_VT));
}
/* No song line under Custom (as in 1.9; user 2026-12-01: our song name is parked, RADIO-INJECT.md sec. 5). The game's
   "current track of a station" 0xF9C0B0 answers NULL (no track) for Custom: 37-byte cave RI_BLANK compares rdi with the
   unlocked station pointer (bss RI_BLANK_ST, written here) and otherwise chains to the notrack cave 0xE802170
   (Custom radio group: site 0xF9C0B0 -> 0xE802170). Verify callers in game. */
#define RI_BLANK    0xE802400u     /* own memory block */
/* v2 (37 B, runs/radiomulti/blank2/blank2.asm): also NULL for the live label hop station (own RI_BLANK_HOP, 0 = none), so
   the hop never shows that station's own song title under Custom (flicker, console 2026-12-03) */
#define RI_BLANK_HOP 0xE802438u
static const uint8_t RI_BLANK_CODE[37] = { 0x48, 0x8b, 0x05, 0x71, 0x0a, 0xee, 0xff, 0x48, 0x39, 0xc7, 0x74, 0x11, 0x48, 0x8b, 0x05, 0x25,
    0x00, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x08, 0x48, 0x39, 0xc7, 0x75, 0x03, 0x31, 0xc0, 0xc3,
    0xe9, 0x4b, 0xfd, 0xff, 0xff };
static const uint8_t NOTRACK_JMP[7] = { 0xe9, 0xbb, 0x60, 0x86, 0x0d, 0x90, 0x90 };   /* Custom radio group: site -> notrack cave 0xE802170 */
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
#define RI_STAY_SLOT 0xA2AD0B0u
#define RI_STAY_ORIG 0x189CA20u
static const uint8_t RI_STAY_CODE[50] = { 0x55, 0x48, 0x89, 0xe5, 0x53, 0x50, 0x48, 0x89, 0xf3, 0xe8, 0x92, 0xa5, 0x09, 0xf3, 0x84, 0xc0,
    0x74, 0x19, 0x48, 0x8b, 0x0d, 0xdf, 0x09, 0xee, 0xff, 0x48, 0x85, 0xc9, 0x74, 0x0d, 0x48, 0x39,
    0xcb, 0x75, 0x08, 0xff, 0x05, 0x0f, 0x00, 0x00, 0x00, 0x31, 0xc0, 0x48, 0x83, 0xc4, 0x08, 0x5b,
    0x5d, 0xc3 };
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
/* Song in the wheel label (idea and method from lowbit's viradio, PR #122, adapted to the game-audio Custom radio):
   Custom's name on the wheel is the game text object of key 0xFD094486 ({vtable GAME_TEXT_VTABLE, char*}, captured by
   rc_cap_install / rc_cap_poll at CAP_RES). Its string pointer goes to one of two buffers in the own block, used in
   turn so the game never reads a half-written text: "<station>~n~<song>" while the radio is on (~n~ = the game's line
   break), "<station>" when off (the current folder's name, see ri_label). The song name is the staging text vi-radio.elf
   writes (RADIO_SONG). The wheel builds the label when its selection changes, so a new song shows the next time the
   wheel moves onto Custom.
   Only use a station name observed in the running game. The two label
   buffers belong to this build and are large enough for the playlist hint. */
#define RI_LBL_A   0xE810000u
#define RI_LBL_B   0xE810100u
#define RI_LBL_N   0x100u
static int lv_first_title(void);
static uint64_t g_lbl_obj, g_lbl_orig; static char g_lbl_last[RI_LBL_N]; static int g_lbl_on;
static int g_lv_req; static int64_t g_lv_req_t; static char g_lv_prev[RI_LBL_N];   /* live label: the text changed (lv_tick) */
/* The game rebuilds its text now and then (console 2026-12-07: the captured object's memory held other data after some
   rests, and the wheel showed "Thrillbilly Mud Club Radio" with no song and no hint): the wheel then gets a new object
   for key 0xFD094486. Arm the one-shot capture again, so the next wheel view of Custom finds it and writes "Custom" into
   it, as at the first view. Only when the object stays wrong for 10 s while the game runs: while the game is suspended
   for rest mode, the object reads wrong for a moment and is fine again after the wake (console 2026-12-07). The game
   runs while the inject cave's call count (RS +0x30) keeps moving; a second without it starts the 10 s again.
   Wrong = gone (empty, unreadable, not the text class, no string), or holding another text after it had worked (the
   game reused it); one that never held Custom's name is left alone as before. Only while the site is the names jump
   (else the icon hook has it), at most every 10 s, 30 times per game. */
static uint64_t g_lbl_good, g_lbl_lost; static uint32_t g_lbl_calls; static int g_lbl_rearms, g_lbl_bad, g_lbl_blips;
static int64_t g_lbl_rearm_t, g_lbl_live_t, g_lbl_ran_t, g_lbl_seen_t;
static void ri_label_lost(uint64_t obj, const char *why) {
    int64_t now = now_ms(); uint32_t calls = 0;
    phys_rw(g_base + RADIO_STATE + 0x30, &calls, 4, 0);
    g_lbl_bad++;
    if (now - g_lbl_seen_t > 1000) g_lbl_live_t = 0;             /* no check for a second: the payload was suspended too */
    g_lbl_seen_t = now;
    if (calls != g_lbl_calls) { g_lbl_calls = calls; g_lbl_ran_t = now; }
    if (now - g_lbl_ran_t > 1000) { g_lbl_live_t = 0; return; }   /* the game has not run for a second */
    if (!g_lbl_live_t) g_lbl_live_t = now;
    if (now - g_lbl_live_t < 10000) return;
    if (obj != g_lbl_lost) { g_lbl_lost = obj; lg("Radio inject: wheel label object %llx %s", (unsigned long long)obj, why); }
    uint8_t site[8];
    if (g_lbl_rearms >= 30 || now - g_lbl_rearm_t < 10000 || phys_rw(g_base + CAP_SITE, site, 8, 0) || memcmp(site, CAP_SITE_PAY, 8)) return;
    g_lbl_rearm_t = now; g_lbl_bad = 0; g_lbl_live_t = 0;
    lg("Radio inject: arming the name capture again (%d of 30)", ++g_lbl_rearms);
    rc_cap_install();
}
static void ri_label_fine(uint64_t obj) {     /* the label works with this object */
    if (g_lbl_bad && g_lbl_blips < 10) {
        g_lbl_blips++; lg("Radio inject: wheel label object %llx read wrong %d time(s), fine again", (unsigned long long)obj, g_lbl_bad);
    }
    g_lbl_bad = 0; g_lbl_live_t = 0; g_lbl_good = obj; g_lbl_lost = 0;
}
/* Station list rebuilt (#269): ri_unlock arms the capture again, and the capture cave writes "Custom" into the string of
   the object the wheel asks for. While that is still the object the label works with, its string is one of our buffers,
   so the first wheel view after the rebuild showed "Custom". Such an object is kept as it is, with no new capture. An
   object that reads wrong (the #215 re-arm) never passes these checks. */
static int rc_cap_reuse(void) {
    uint64_t obj = g_lbl_good, vt = 0, str = 0; uint32_t one = 1;
    if (!obj || obj != g_lbl_obj || rc_rd(obj, &vt, 8) || vt != g_base + GAME_TEXT_VTABLE || rc_rd(obj + 8, &str, 8) ||
        (str != g_base + RI_LBL_A && str != g_base + RI_LBL_B)) return 0;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 1) || phys_rw(g_base + CAP_RES + 8, &one, 4, 1)) return 0;
    g_rc_cap = 2;
    lg("Radio: name object %llx still carries our label: kept, no new capture", (unsigned long long)obj);
    return 1;
}
static void ri_label(void) {
    if (g_rc_cap != 2) return;   /* folder names: ri_tick loads them once folders.txt is ready; "Custom" until then */
    uint64_t obj = 0, vt = 0, str = 0, a = g_base + RI_LBL_A, b = g_base + RI_LBL_B;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 0)) return;
    if (!obj || rc_rd(obj, &vt, 8)) { ri_label_lost(obj, "is gone (unreadable): the game rebuilt its text"); return; }
    if (vt != g_base + GAME_TEXT_VTABLE || rc_rd(obj + 8, &str, 8) || !str) {
        ri_label_lost(obj, "is no text object any more: the game rebuilt its text"); return;
    }
    int mine = str == a || str == b;
    if (obj != g_lbl_obj) { g_lbl_obj = obj; g_lbl_orig = 0; g_lbl_last[0] = 0; }
    if (!mine) {   /* take the object only while it still holds the hidden station's own name: if the game reused it for
                      another text (mixed wheel names, user 2026-12-03), writing would put "Custom" on that other name */
        static const char want[] = "Thrillbilly Mud Club Radio"; char cur[sizeof want] = {0}; static uint64_t warned;
        int rr = rc_rd(str, cur, sizeof want - 1);   /* its own name, or "Custom" written into it in place (rc_cap_poll) */
        if (rr || !label_text_is_custom(cur, sizeof cur)) {
            if (warned != str) {
                warned = str;
                for (size_t i = 0; i < sizeof cur - 1; i++) if ((unsigned char)cur[i] < 0x20) cur[i] = '.';
                lg("Radio inject: wheel label object %llx now holds \"%s\" (string %llx): not Custom's, not written", (unsigned long long)obj, cur, (unsigned long long)str);
            }
            if (obj == g_lbl_good) ri_label_lost(obj, "was reused for another text");
            return;
        }
        g_lbl_orig = str; g_lbl_last[0] = 0;
        lg("Radio inject: wheel label object %llx (string %llx)", (unsigned long long)obj, (unsigned long long)str);
    }
    ri_label_fine(obj);
    /* radio on (any station, like the game's stations) held 0.5 s, and a song name from the player */
    uint64_t ro = 0; uint8_t on = 0; char song[128] = {0}, t[RI_LBL_N], now[RI_LBL_N];
    rc_rd(g_base + RADIO_OBJECT, &ro, 8); if (ro) rc_rd(ro + 0x1008, &on, 1);
    static int seen; static int64_t seen_t;
    if (on != seen) { seen = on; seen_t = now_ms(); }
    if (now_ms() - seen_t >= 500) g_lbl_on = seen == 1;
    phys_rw(g_base + RADIO_SONG, song, sizeof song - 1, 0);
    /* station name (#269): the current folder's name from folders.txt (station.txt, else the folder's own name), cut as
       the player cuts it (22 bytes, whole UTF-8 characters, no "~", which the game reads as a code); "Custom" if none */
    char name[23]; const char *nm = g_fic_name[g_fold][0] ? g_fic_name[g_fold] : "Custom"; size_t m = strlen(nm);
    if (m > 22) { m = 22; while (m && ((unsigned char)nm[m] & 0xC0) == 0x80) m--; }
    for (size_t i = 0; i < m; i++) name[i] = nm[i] == '~' ? '-' : nm[i];
    name[m] = 0;
    if (g_lbl_on && song[0]) {                     /* R2 / L2 hint with the game's own glyphs (lowbit's label) */
        /* With more than one playlist (folders with songs; L3 in the wheel switches, rc_pad) the hint also says so and
           which one plays: "L3 Playlist 2/4" (INPUT_SCRIPT_LS, the L3 glyph, sits in the game's input name table next
           to INPUT_SCRIPT_LT / RT). The station line above already names the playlist. One playlist: no L3 hint. */
        int np = 0, cur = 0;
        for (int k = 0; k < g_fic_n; k++) if (g_fic_songs[k]) { np++; if (k == g_fold) cur = np; }
        char hint[96];
        if (np > 1 && cur) snprintf(hint, sizeof hint, "~n~~n~~INPUT_SCRIPT_LT~ ~INPUT_SCRIPT_RT~ Skip song   ~INPUT_SCRIPT_LS~ Playlist %d/%d", cur, np);
        else snprintf(hint, sizeof hint, "~n~~n~~INPUT_SCRIPT_LT~ ~INPUT_SCRIPT_RT~ Skip song");   /* empty line: buttons apart from the song */
        /* the player writes the lines itself (<= 80 bytes): station or folder ~n~ title [~n~ artist]. With one folder its
           station line is always "Custom", so ours goes there; with several, the player's line stays (it names the folder
           its song is from while a folder switch is under way). An older player wrote one line "Artist - Title" without
           a ~n~: the station goes on top. */
        const char *line = strstr(song, "~n~");
        if (!line || g_fic_n == 1) snprintf(t, sizeof t, "%s~n~%s", name, line ? line + 3 : song);
        else snprintf(t, sizeof t, "%s", song);
        size_t hl = strlen(hint), room = RI_LBL_N - 1 - hl, n = strlen(t);
        if (n > room) { n = room; while (n && ((unsigned char)t[n] & 0xC0) == 0x80) n--; while (n && t[n - 1] == '~') n--; }
        memcpy(t + n, hint, hl + 1);
    } else snprintf(t, sizeof t, "%s", name);
    size_t l = strlen(g_lbl_last) + 1;                 /* the bss clear or the capture cave wrote over our text: again */
    if (mine && g_lbl_last[0] && (rc_rd(str, now, l) || memcmp(now, g_lbl_last, l))) g_lbl_last[0] = 0;
    if (!strcmp(t, g_lbl_last)) return;
    uint64_t buf = str == a ? b : a;
    if (phys_rw(buf, t, strlen(t) + 1, 1) || rc_wr(obj + 8, &buf, 8)) { lg("Radio inject: wheel label write failed"); return; }
    strcpy(g_lbl_last, t);
    if (mine) phys_rw(str, t, strlen(t) + 1, 1);      /* the old buffer too: a view still holding the old pointer shows the
                                                          new song, not the previous one (flicker, console 2026-12-03) */
    lg("Radio inject: wheel label \"%s\"", t);
    /* live label v3: only a new SONG starts a hop (both texts carry a song); station <-> station + song (the radio
       switching off/on while the player scrolls the wheel) never does (console 2026-12-03: hops during scrolling).
       Mode 2 (no hop) also refreshes for station -> station + song, else the first song after tuning in or switching
       the radio on showed only once the wheel was opened again (#277) */
    if (g_lv_prev[0] && strcmp(t, g_lv_prev) && strstr(t, "~n~") && (strstr(g_lv_prev, "~n~") || lv_first_title())) { g_lv_req = 1; g_lv_req_t = now_ms(); }
    snprintf(g_lv_prev, sizeof g_lv_prev, "%s", t);
}
/* Station bitmap (own block RI_BM, ri.c v2): every station sound id marked here gets our music in the inject cave, besides
   RS.target. Used by the live label hop (the neighbour plays our song during the hop = no blip of its own music) and by
   the folder stations. A local copy; written whole when it changes and checked again every second (the own block is
   new at every game start). */
#define RI_BM 0xE802C00u
static uint8_t g_rbm[128]; static int g_rbm_dirty = 1; static int64_t g_rbm_chk;
static void rbm_set(uint32_t id, int on) {
    if (id >= 1024) return;
    uint8_t b = g_rbm[id >> 3], m = (uint8_t)(1u << (id & 7)), nb = on ? (uint8_t)(b | m) : (uint8_t)(b & ~m);
    if (nb != b) { g_rbm[id >> 3] = nb; g_rbm_dirty = 1; }
}
static void rbm_sync(void) {
    int64_t now = now_ms();
    if (!g_rbm_dirty && now - g_rbm_chk < 1000) return;
    g_rbm_chk = now;
    uint8_t cur[128];
    if (!g_rbm_dirty && !phys_rw(g_base + RI_BM, cur, sizeof cur, 0) && !memcmp(cur, g_rbm, sizeof cur)) return;
    if (!phys_rw(g_base + RI_BM, g_rbm, sizeof g_rbm, 1)) g_rbm_dirty = 0;
}
static uint32_t g_lv_mute = 0xFFFF; static int64_t g_lv_mute_end; static int g_lv_blankhop;   /* the hop station's sound id while it plays our song */
static void lv_mute(uint64_t st) {
    uint16_t id = 0xFFFF;
    if (g_lv_mute != 0xFFFF) { rbm_set(g_lv_mute, 0); g_lv_mute = 0xFFFF; }
    if (st && !rc_rd(st + 8, &id, 2) && id != 0xFFFF && id != (uint16_t)g_ri_target) { g_lv_mute = id; rbm_set(id, 1); }
    if (g_ri_blank == 1 && st && !phys_rw(g_base + RI_BLANK_HOP, &st, 8, 1)) g_lv_blankhop = 1;   /* no song line for it while the hop runs */
    g_lv_mute_end = 0;
    rbm_sync();
    lg("Radio live label: hop station sound id %u plays our song", g_lv_mute);
}
/* unmute the hop station and clear the blank cave's hop word (its song line back); also when the station list is
   rebuilt */
static void lv_hop_clear(void) {
    if (g_lv_mute != 0xFFFF) { rbm_set(g_lv_mute, 0); g_lv_mute = 0xFFFF; rbm_sync(); }
    if (g_lv_blankhop) { uint64_t z = 0; if (!phys_rw(g_base + RI_BLANK_HOP, &z, 8, 1)) g_lv_blankhop = 0; }
}
static void lv_unmute_tick(void) {      /* 1.5 s after the hop ended; at once when the player is on that station by choice */
    if (g_lv_mute == 0xFFFF) { lv_hop_clear(); return; }   /* only a hop word left whose write failed */
    int64_t now = now_ms();
    if (!g_lv_mute_end) g_lv_mute_end = now + 1500;
    uint64_t ro = 0, c = 0; uint16_t id = 0xFFFF;
    if (!rc_rd(g_base + RADIO_OBJECT, &ro, 8) && ro && !rc_rd(ro + 0xF68, &c, 8) && c && !rc_rd(c + 8, &id, 2) && id == g_lv_mute) g_lv_mute_end = now;
    if (now < g_lv_mute_end) return;
    lv_hop_clear();
    lg("Radio live label: hop station back to its own music");
}
/* Live label (RADIO-INJECT.md sec. 8). Method from lowbit's viradio (PR #122, label.c label_refresh, reused with the
   user's permission): the wheel builds a station's label only on a selection change, which it queues as a script event
   for listener 0x2C790E9C in the queued-script-event manager [RVA 0xE684FF0] (+0x10 lock, +0x30 bucket count low 28 bits,
   +0x38 buckets of 0x210 B: 16 control bytes + 16 entries {u64 key, u32 cap, u32 count, u32 head, u32 pad, u64 ring of
   24-B events}; dispatcher 0x512E740 pops ring[head], head = (head + 1) % cap, count-- under the lock [seen]). Event
   {u32 0x984750E7, u32 index in radio +0x40, u64 list 0x0D2342B225F3C684, u32 0, u32 7}. The script ignores a selection
   of the index it already has, so: select the neighbour, then Custom again (~0.25 s; the neighbour is heard that long).
   Safer than the PR (lowbit's note: a player move during the hop could leave the wheel one selection behind):
   - starts only with the wheel open on Custom for 400 ms, the queue empty with its head unchanged for 400 ms (no wheel
     move), the pad held word unchanged 300 ms, L2 / R2 released, right stick centred (pad +0x40 / +0x44), and the
     wheel's OWN last event (ring[head - 1]) = radio list + Custom's index (= the highlight is on Custom);
   - each write: queue re-read (count 0, same head / cap / ring), slot written, re-read (still count 0) before count = 1,
     then our event checked in its slot; any difference = the wheel pushed: our event is not used / theirs stands;
   - Custom goes back in only when no event of the wheel's own came; a foreign event = the player moved: their choice
     stands (the script follows it; our second event never comes after it). Neighbour event not served in 2 s = taken
     back out of the queue (count 0 again), never left to fire later;
   - verify: radio on the station of the wheel's last own event (W)? If not, ONE heal event for W, checked; still wrong =
     off for this game;
   - at most one hop per label text, 0.7 s apart; 2 failures = off for this game. Any read failing = nothing written.
   v2: the hop station plays OUR song while the hop runs (station bitmap, ri.c v2) and shows no song line (blank2.asm), so
   nothing of that station is heard or seen. Both events go in one write. On by default; radio.txt live_label=0 = off. */
#define LV_EVENTS 0xE684FF0u
#define LV_LISTEN 0x2C790E9Cull
#define LV_SELECT 0x984750E7u
#define LV_LIST   0x25F3C684u                    /* low half of the event's list value; the high half changes per launch (console 2026-12-03: 0x282C0DFC / lowbit 0x0D2342B2) */
#define LV_PAD_RX 0xDF7FCF0u                      /* pad 0 +0x40 RX, +0x44 RY floats (check on 01.003.001) */
/* queue slot [seen, runs\lvbug\LVBUG.md]: +0 u32 key (+4 junk), +8 cap, +0xC count, +0x10 head (pop), +0x14 TAIL (push:
   the game's push 0x32643F0 writes ring[tail], tail = (tail + 1) % cap, count + 1). Healthy: (head + count) % cap == tail.
   Before 2026-12-04 our push never moved tail (lowbit's PR the same): head ran ahead of tail for the rest of the game and
   the wheel popped old events = wrong station names (console: head 0 tail 4 count 0; head = tail fixed the names live). */
typedef struct { uint64_t key; uint32_t cap, count, head, tail; uint64_t ring; } lv_q;
typedef struct { uint32_t id, index; uint64_t list; uint32_t zero, arg; } lv_ev;
static int g_lv_cfg = -1, g_lv_off;              /* radio.txt live_label (read once per game); 1 = off for this game */
static struct {
    int stage, fails, heal; int64_t t, open_t, pad_t, q_t, last_hop;
    uint32_t pad_last, q_head, q_cap, head0, idx, other;
    uint64_t entry, ring, neighbour, list; char done_for[RI_LBL_N];   /* list = the wheel's own value, copied */
} g_lv;
static int lv_first_title(void) {             /* station -> station + song: refresh in mode 2 only, even for the song shown last */
    if (g_lv_cfg != 2) return 0;
    g_lv.done_for[0] = 0;
    return 1;
}
static void lv_reset(void) { memset(&g_lv, 0, sizeof g_lv); g_lv_cfg = -1; g_lv_off = 0; g_lv_req = 0; g_lv_prev[0] = 0; }
static int lv_cfg(void) {
    if (g_lv_cfg >= 0) return g_lv_cfg;
    /* default 2 (console 2026-12-04: the same-station refresh is smooth, ~65 ms, names stay right with the tail fix);
       radio.txt live_label=0 off, 1 = the old neighbour hop */
    FILE *f = fopen(RADIO_DIR "/radio.txt", "r"); char l[128];
    g_lv_cfg = 2;
    /* 1 = hop via the neighbour station; 2 = one "focus Custom" event for Custom itself (no hop, no flicker; test
       2026-12-04: the game's own list code re-sends focus for the current index to refresh, LVBUG.md) */
    if (f) { while (fgets(l, sizeof l, f)) if (!strncmp(l, "live_label=", 11)) { int v = atoi(l + 11); g_lv_cfg = v == 1 || v == 2 ? v : 0; } fclose(f); }
    lg("Radio live label: %s (radio.txt live_label=%d)", g_lv_cfg == 2 ? "on, same-station refresh" : g_lv_cfg ? "on, hop" : "off", g_lv_cfg);
    return g_lv_cfg;
}
/* the label listener's queue entry; 0 = not found / not sane */
static uint64_t lv_queue(lv_q *q) {
    uint64_t mgr = 0, tab = 0; uint32_t n = 0;
    if (rc_rd(g_base + LV_EVENTS, &mgr, 8) || !mgr || rc_rd(mgr + 0x38, &tab, 8) || !tab || rc_rd(mgr + 0x30, &n, 4)) return 0;
    n &= 0xFFFFFFF;
    for (uint32_t b = 0; b < n && b < 64; b++) {
        uint8_t bk[0x210];
        if (rc_rd(tab + b * 0x210ull, bk, sizeof bk)) return 0;
        for (int s = 0; s < 16; s++) {
            memcpy(q, bk + 0x10 + s * 0x20, sizeof *q);
            /* console 2026-12-04: only the low 32 bits are the key; the high half held 0x10 this game (0x102c790e9c) */
            if (bk[s] < 0x80 && (uint32_t)q->key == (uint32_t)LV_LISTEN)
                return q->cap && q->cap <= 64 && q->ring && q->head < q->cap && q->count <= q->cap ? tab + b * 0x210ull + 0x10 + s * 0x20ull : 0;
        }
    }
    return 0;
}
/* the wheel's station list; Custom's index or -1 */
static int lv_stations(uint64_t *st, uint32_t *wheel) {
    uint64_t ro = 0; *wheel = 0;
    if (rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro || rc_rd(ro + 0x964, wheel, 4) || *wheel < 2 || *wheel > 64 ||
        rc_rd(ro + 0x40, st, *wheel * 8ull)) { *wheel = 0; return -1; }
    for (uint32_t i = 0; i < *wheel; i++) if (st[i] == g_ri_st) return (int)i;
    return -1;
}
/* #139 (lowbit, PR #174): Custom highlighted in the radio wheel, from the wheel's own events in its queue. Opening the
   wheel queues {tab, entry}, a tab change {tab, entry}, L1 / R1 {entry}: LV_SELECT events with list low half 0x77D5B725
   (tab) or LV_LIST (entry; on the RADIO tab its index in the station list +0x40). The ring keeps only the last cap events,
   and other events (X = radio on / off, the weapon wheel) push ours out, so every poll applies the whole ring oldest to
   newest on top of the last result: a tab event clears the entry, an entry event sets it. Cleared while the wheel is
   closed. */
#define RW_TAB 0x77D5B725u
static int wheel_custom_entry(void) {
    lv_q q; lv_ev ev[64]; uint64_t st[64]; uint32_t wheel = 0;
    if (lv_queue(&q) && !rc_rd(q.ring, ev, q.cap * sizeof ev[0]))
        for (uint32_t k = 0; k < q.cap; k++) {
            const lv_ev *e = &ev[(q.head + q.count + k) % q.cap];
            if (e->id != LV_SELECT) continue;
            if ((uint32_t)e->list == RW_TAB) g_rw_entry = -1;
            else if ((uint32_t)e->list == LV_LIST) g_rw_entry = (int)e->index;
        }
    int idx = lv_stations(st, &wheel);
    return idx >= 0 && g_rw_entry == idx;
}
/* newest station selection in the ring (an X press queues 0xB841988C after it: lowbit, PR #175); 0 = found */
static int lv_last_sel(const lv_q *q, lv_ev *out) {
    for (uint32_t k = 1; k <= q->cap; k++) {
        lv_ev e; if (rc_rd(q->ring + (uint64_t)((q->tail + q->cap - k) % q->cap) * sizeof e, &e, sizeof e)) return -1;
        if (e.id == LV_SELECT && (uint32_t)e.list == LV_LIST) { *out = e; return 0; }
    }
    return -1;
}
static uint64_t lv_cur(void) { uint64_t ro = 0, c = 0; if (rc_rd(g_base + RADIO_OBJECT, &ro, 8) || !ro || rc_rd(ro + 0xF68, &c, 8)) return 0; return c; }
/* one event into the EMPTY queue at head: 0 = ours is in (pending or taken), -1 = nothing done, -2 = the wheel pushed too */
static int lv_put(uint32_t index, uint32_t head, uint32_t cap) {
    lv_q q; uint64_t e = lv_queue(&q);
    if (!e || e != g_lv.entry || q.count || q.head != head || q.tail != head || q.cap != cap || q.ring != g_lv.ring) return -1;
    lv_ev ev = { LV_SELECT, index, g_lv.list, 0, 7 }, chk; uint32_t one = 1, nt = (head + 1) % cap;
    uint64_t slot = q.ring + (uint64_t)head * sizeof ev;              /* = ring[tail] (healthy, empty queue) */
    if (rc_wr(slot, &ev, sizeof ev)) return -1;                   /* slot first: the dispatcher reads it only once count = 1 */
    if (lv_queue(&q) != e || q.count || q.head != head || q.tail != head) return -1;   /* the wheel pushed meanwhile */
    if (rc_wr(e + 0x14, &nt, 4) == -1) return -1;                 /* tail + 1, like the game's push */
    if (rc_wr(e + 12, &one, 4) == -1) return -1;                  /* -2 = read back differs (taken already): checked below */
    if (lv_queue(&q) != e || rc_rd(slot, &chk, sizeof chk) || memcmp(&chk, &ev, sizeof ev)) return -2;
    if (!((q.count == 1 && q.head == head) || (!q.count && q.head == (head + 1) % cap))) return -2;
    return 0;
}
/* our pending event out again (count 1 -> 0) while it is still the only one, unserved; 0 = taken out */
static int lv_retract(uint32_t head) {
    lv_q q; lv_ev chk; uint32_t zero = 0;
    if (lv_queue(&q) != g_lv.entry || q.count != 1 || q.head != head ||
        rc_rd(q.ring + (uint64_t)head * sizeof chk, &chk, sizeof chk) || chk.id != LV_SELECT || chk.index != g_lv.other) return -1;
    proc_rw(g_pid, g_lv.entry + 12, &zero, 4, 1);
    proc_rw(g_pid, g_lv.entry + 0x14, &head, 4, 1);   /* tail back too */
    return lv_queue(&q) == g_lv.entry && !q.count && q.head == head && q.tail == head ? 0 : -1;
}
static int lv_input_idle(int64_t now) {
    uint32_t h = 0; float rs[2] = {0};
    if (rc_rd(g_base + PAD0_HELD, &h, 4) || rc_rd(g_base + LV_PAD_RX, rs, 8)) { g_lv.pad_t = now; return 0; }
    (void)rs;   /* v3b: the stick may stay pushed toward Custom (the wheel's own selection; a move of the highlight is
                   caught by the queue / last-event checks); only buttons count, L2 / R2 must be up */
    if (h != g_lv.pad_last || (h & 3)) { g_lv.pad_last = h; g_lv.pad_t = now; }
    return now - g_lv.pad_t >= 150;                 /* v4: no button change for 0.15 s */
}
static void lv_fail(const char *why) {
    lg("Radio live label: %s", why);
    g_lv.stage = 0;
    if (++g_lv.fails >= 2 && !g_lv_off) { g_lv_off = 1; lg("Radio live label: off for this game (2 failures)"); }
}
static void lv_to_verify(int64_t now, const char *why) {
    if (why) lg("Radio live label: %s", why);
    /* mode 2 sent a focus event for Custom itself: no hop to check or heal, and in a passenger seat the radio's station
       pointer is not Custom, so the check would "heal" a selection that is right and then turn the label off (#277) */
    if (g_lv.idx == g_lv.other) { g_lv.stage = 0; return; }
    g_lv.stage = 3; g_lv.t = now;
}
/* every 50 ms (game loop), Custom by radio inject only */
static void lv_tick(void) {
    if (!g_game || g_rc_state != 2 || g_ri != 1 || !g_ri_st) { g_lv_req = 0; g_lv.stage = 0; return; }
    rbm_sync();
    if (!g_lv.stage) lv_unmute_tick();
    if (g_lv_off || !lv_cfg()) { g_lv_req = 0; g_lv.stage = 0; return; }
    int64_t now = now_ms();
    int open = wheel_on_custom(lv_cfg() == 1), idle = lv_input_idle(now);   /* mode 2 sends no hop: the highlight is enough (#277) */
    if (!open) g_lv.open_t = now;
    lv_q q; uint64_t e = lv_queue(&q);
    {   /* guard (2026-12-04): empty queue with head != tail = broken by an old push (ours before this fix, or an earlier
           payload in this game): head = tail, only when the same values were seen on the previous tick too (50 ms) */
        static uint64_t ge; static uint32_t gh, gt; static int gseen;
        if (e && !q.count && q.cap && q.cap <= 64 && q.head != q.tail && q.tail < q.cap) {
            if (gseen && ge == e && gh == q.head && gt == q.tail) {
                uint32_t t = q.tail; int r = proc_rw(g_pid, e + 0x10, &t, 4, 1);
                lg("Radio live label: wheel queue repaired (head %u -> tail %u) rc %d", q.head, q.tail, r);
                gseen = 0; e = lv_queue(&q);
            } else { gseen = 1; ge = e; gh = q.head; gt = q.tail; }
        } else gseen = 0;
    }
    if (!e || q.count || q.head != g_lv.q_head || q.cap != g_lv.q_cap) { g_lv.q_t = now; if (e) { g_lv.q_head = q.head; g_lv.q_cap = q.cap; } }
    uint64_t st[64]; uint32_t wheel = 0; lv_ev last;
    if (g_lv.stage == 0) {
        if (!g_lv_req) return;
        if (now - g_lv_req_t > 5000 || (!open && now - g_lv_req_t > 600)) { g_lv_req = 0; return; }   /* not shown now: built fresh on the next view */
        if (!open || now - g_lv.open_t < 150 || !idle || !e || now - g_lv.q_t < 150 || now - g_lv.last_hop < 600) {   /* v4: 0.15 s / 0.15 s / 0.6 s (tail fixed) */
            static int64_t why_for;                   /* once per request, after 1.5 s: which rule holds the hop back */
            if (now - g_lv_req_t > 1500 && why_for != g_lv_req_t) {
                why_for = g_lv_req_t;
                lg("Radio live label: waiting: wheel on Custom %d (%lld ms), buttons quiet %d, queue %d (quiet %lld ms: count %u head %u cap %u), since last hop %lld ms",
                   open, (long long)(now - g_lv.open_t), idle, e != 0, (long long)(now - g_lv.q_t), q.count, q.head, q.cap, (long long)(now - g_lv.last_hop));
            }
            return;
        }
        if (!strcmp(g_lbl_last, g_lv.done_for)) { g_lv_req = 0; return; }
        int idx = lv_stations(st, &wheel);
        if (idx < 0 || lv_last_sel(&q, &last)) { g_lv_req = 0; return; }
        if (last.id != LV_SELECT || (uint32_t)last.list != LV_LIST || last.index != (uint32_t)idx) {
            lg("Radio live label: wheel's last event %08x idx %u list %016llx is not Custom (%d): no hop",
               last.id, last.index, (unsigned long long)last.list, idx);
            g_lv_req = 0; return;
        }
        uint32_t other = lv_cfg() == 2 ? (uint32_t)idx : (uint32_t)idx + 1 < wheel ? (uint32_t)idx + 1 : (uint32_t)idx - 1;
        g_lv_req = 0;
        if (!st[other]) return;
        g_lv.list = last.list; g_lv.entry = e; g_lv.ring = q.ring; g_lv.head0 = q.head; g_lv.idx = (uint32_t)idx; g_lv.other = other; g_lv.neighbour = st[other];
        g_lv.heal = 0; g_lv.last_hop = now; snprintf(g_lv.done_for, sizeof g_lv.done_for, "%s", g_lbl_last);
        if (other != (uint32_t)idx) lv_mute(st[other]);   /* before the event: the neighbour never plays its own song */
        int r = lv_put(other, q.head, q.cap);      /* v3: one event at a time again, like the PR (the one-write v2 is
                                                      suspected in the mixed names/icons, console 2026-12-03) */
        if (r == -1) { lg("Radio live label: queue changed before the write: no hop"); g_lv_mute_end = now; return; }
        if (r == -2) { lv_to_verify(now, "the wheel pushed during the write: checking it"); return; }
        g_lv.stage = other == (uint32_t)idx ? 4 : 1; g_lv.t = now;
        if (g_lv.stage == 4) lg("Radio live label: focus event for Custom %u (no hop)", (unsigned)idx);
        else lg("Radio live label: hop to station %u (Custom %u)", other, (unsigned)idx);
        return;
    }
    if (!e || e != g_lv.entry || q.ring != g_lv.ring || q.cap != g_lv.q_cap) { lv_fail("queue moved during the hop: stopped"); return; }
    uint32_t cap = q.cap, h1 = (g_lv.head0 + 1) % cap, h2 = (g_lv.head0 + 2) % cap;
    uint64_t cur = lv_cur();
    if (g_lv.stage == 4) {                        /* mode 2: our one event for Custom pending or taken */
        int pend = q.count == 1 && q.head == g_lv.head0, taken = !q.count && q.head == h1;
        if (taken) { lg("Radio live label: focus event served (%lld ms)", (long long)(now - g_lv.t)); g_lv.stage = 0; g_lv.fails = 0; return; }
        if (!pend) { lv_to_verify(now, "the player moved the wheel: their choice stands"); return; }
        if (now - g_lv.t > 2000) { if (!lv_retract(g_lv.head0)) lv_fail("focus event not served in 2 s: taken back out"); else lv_to_verify(now, "focus event not served in 2 s"); }
        return;
    }
    if (g_lv.stage == 1) {                        /* ours (the neighbour) pending or taken, nothing else may have come */
        int pend = q.count == 1 && q.head == g_lv.head0, taken = !q.count && q.head == h1;
        if (!pend && !taken) { lv_to_verify(now, "the player moved the wheel during the hop: their choice stands"); return; }
        if (pend) {
            if (now - g_lv.t <= 2000) return;
            if (!lv_retract(g_lv.head0)) lv_fail("the neighbour's event was not served in 2 s: taken back out");
            else lv_to_verify(now, "the neighbour's event was not served in 2 s and could not be taken back");
            return;
        }
        if (cur != g_lv.neighbour && now - g_lv.t < 1000) return;      /* wait for the retune (or 1 s) */
        if (!idle && now - g_lv.t < 2000) return;                       /* a quiet moment for the second event */
        if (lv_put(g_lv.idx, h1, cap)) { lv_to_verify(now, "the wheel moved before Custom went back: their choice stands"); return; }
        g_lv.stage = 2; g_lv.t = now;
        return;
    }
    if (g_lv.stage == 2) {                        /* ours (Custom) pending or taken */
        int pend = (q.count == 2 && q.head == g_lv.head0) || (q.count == 1 && q.head == h1), taken = !q.count && q.head == h2;
        if (!pend && !taken) { lv_to_verify(now, NULL); return; }       /* a wheel event after ours: checked */
        if (pend) { if (now - g_lv.t > 2000) lv_to_verify(now, "Custom's event not served in 2 s (it stays, it selects Custom)"); return; }
        if (cur == g_ri_st) { lg("Radio live label: label rebuilt (hop via %u, %lld ms)", g_lv.other, (long long)(now - g_lv.last_hop)); g_lv.stage = 0; g_lv.fails = 0; return; }
        if (now - g_lv.t >= 1000) lv_to_verify(now, NULL);
        return;
    }
    /* stage 3, verify: the wheel's highlight = its last event W (ring[head - 1]); the radio must be on station W */
    if (q.count) { if (now - g_lv.t > 3000) lv_fail("verify: the queue stays busy"); return; }
    if (now - g_lv.t < 300) return;
    lv_stations(st, &wheel);
    if (!wheel || lv_last_sel(&q, &last)) { lv_fail("verify: no radio selection in the queue"); return; }
    if (last.id != LV_SELECT || last.list != g_lv.list || last.index >= wheel) { lv_fail("verify: last event is not a radio selection (no heal)"); return; }
    if (cur == st[last.index]) { lg("Radio live label: verified, radio on the wheel's selection %u", last.index); g_lv.stage = 0; return; }
    if (now - g_lv.t < 1000) return;              /* a retune can take a moment */
    if (g_lv.heal) {
        g_lv_off = 1; g_lv.stage = 0;
        lg("Radio live label: radio %llx is not on the wheel's selection %u after a heal: off for this game", (unsigned long long)cur, last.index);
        return;
    }
    if (!idle) { if (now - g_lv.t > 4000) lv_fail("verify: no quiet moment for the heal"); return; }
    g_lv.heal = 1; g_lv.t = now;
    if (lv_put(last.index, q.head, cap)) { lv_fail("heal: queue changed"); return; }
    lg("Radio live label: heal: event for the wheel's selection %u (radio was %llx)", last.index, (unsigned long long)cur);
}
/* Own wheel icon (RADIO-INJECT.md sec. 7; game facts from the user's notes + our dump decode, our own code). Custom's row
   uses the donor station's icon key (The Vault). The image hook hands ours out for that key; anything failing = The Vault stays.
   1. ri_iconhook (radioinject/icon.c, RI_ICONHOOK) is put on the text lookup site 0x1E19C40 (a game UI thread) as soon as
      Custom is set up, in front of the name capture when that still waits for the wheel to ask Custom's name. It keeps the
      site until the game asks for a text, however long that takes: at that one lookup it calls the UI image factory
      0x8E418B0(1, 1, &{128, 128}, 0, 0, 0) (= RawImage::Create, format 1 RGBA) -> image, count +1, and starts one helper
      thread (libkernel pthread_create), which sleeps until step 3. The factory never makes a GPU texture (+0x10 stays 0).
   2. image +0x38 -> plane {u32 w, u32 h, u64 pitch, u64 size, u8 *data}: 128 rows of 512 B from RI_ICON_RGBA (ri_icon.h,
      made from one .rgba file by the Makefile; /data/leonida-ee/radio/icon-bgra.txt swaps R and B for a test).
   3. The helper calls GetTexture 0x8E51250(image, tm) (image vtable slot 22) with tm = [[0xAEE73D0] + 0x9E80] (UI HAL's
      texture manager, vtable 0xA341A98; the other HAL 0xAEE73D8 as fallback). It makes the texture on
      our helper while tm +0x48 (its render thread) is 0, as in every console log; else (0x1443854) it queues it and
      waits for that thread, which only our helper may do. Result: [image+0x10] = texture (vtable 0xA341D40),
      [[tex+0x60]] = grcTexture (128x128).
   4. How the picture reaches the wheel without touching the game's icon slots: "Own VI icon v3" below. */
#include "ri_icon.h"
#include "ri_iconhook.h"
#define RI_IC       0xE6E2E50u                 /* {u32 req, u32 done, u64 img, u64 tm, u64 pthread_create, u64 tex} 0x28 B */
#define RI_HAL_A    0xAEE73D0u                 /* bss pointers to the two UI HALs; HAL +0x9E80 = texture manager */
#define RI_HAL_B    0xAEE73D8u
#define RI_TM_VT    0xA341A98u                 /* texture manager vtable (RVA) */
#define RI_TEX_VT   0xA341D40u                 /* UI texture vtable (RVA; VA 0xA741D40) */
static int g_ic;                              /* 0 not yet, 1 waiting for the image, 3 waiting for its texture, 2 ready, -1 off */
static int64_t g_ic_t;
static uint64_t g_ic_tex, g_ic_ui, g_ic_img;  /* our one picture: grcTexture, UI texture, image */
static int tex_dims_ok(uint64_t t, int want128) {
    uint16_t wh[2] = {0};
    if (t < 0x100000000ull || (t & 7) || rc_rd(t + 0x38, wh, 4)) return 0;
    return want128 ? wh[0] == 0x80 && wh[1] == 0x80 : wh[0] >= 1 && wh[0] <= 4096 && wh[1] >= 1 && wh[1] <= 4096;
}
static int ic_cave_ours(void) {
    uint8_t cave[RI_ICONHOOK_LEN], cur[RI_ICONHOOK_LEN];
    hexb(RI_ICONHOOK_HEX, cave, RI_ICONHOOK_LEN);
    return !phys_rw(g_base + RI_ICONHOOK, cur, sizeof cur, 0) && !memcmp(cur, cave, sizeof cave);
}
/* The icon hook is in the text tail, and every text lookup runs it while it has the site: once a second, as guard_tick. */
static void ic_guard(void) {
    if (g_ic != 1 || ic_cave_ours()) return;
    names_site_icon(g_base, 0); g_ic = -1;
    lg("Radio icon: another mod wrote over its hook: taken out, The Vault icon stays");
}
static uint64_t ic_tm(void) {                 /* the UI texture manager (checked by its vtable) */
    static const uint32_t hals[2] = { RI_HAL_A, RI_HAL_B };
    for (int i = 0; i < 2; i++) {
        uint64_t hal = 0, tm = 0, vt = 0;
        if (phys_rw(g_base + hals[i], &hal, 8, 0) || !hal || rc_rd(hal + 0x9E80, &tm, 8) || !tm || rc_rd(tm, &vt, 8)) continue;
        if (vt == g_base + RI_TM_VT) return tm;
    }
    return 0;
}
static uint64_t ic_libkernel(const char *name) {
    static const char *const libs[] = { "libkernel.sprx", "libkernel_web.sprx", "libkernel_sys.sprx" };
    uint32_t h = 0; intptr_t f = 0;
    for (int i = 0; i < 3 && !f; i++) if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) f = kernel_dynlib_dlsym(g_pid, h, name);
    return (uint64_t)f;
}
/* validator: image +0x10 == tex, tex vtable 0xA341D40, [[tex+0x60]] = grcTexture 128x128 */
static uint64_t ic_check_tex(uint64_t img, uint64_t tex) {
    uint64_t link = 0, vt = 0, p60 = 0, g = 0;
    if (!tex || rc_rd(img + 0x10, &link, 8) || link != tex || rc_rd(tex, &vt, 8) || vt != g_base + RI_TEX_VT ||
        rc_rd(tex + 0x60, &p60, 8) || !p60 || rc_rd(p60, &g, 8) || !tex_dims_ok(g, 1)) {
        lg("Radio icon: texture check failed (image %llx link %llx tex %llx vt %llx grc %llx): The Vault icon stays",
           (unsigned long long)img, (unsigned long long)link, (unsigned long long)tex, (unsigned long long)(vt ? vt - g_base : 0),
           (unsigned long long)g);
        return 0;
    }
    return g;
}
#define RI_OWN_ICON 1   /* own VI icon ON again, through the image hook (ip_tick, runs/iconfix/ICONFIX.md): the slot swap
                           (ic_follow) crashed when the game unloaded the wheel icons while playing (console 2026-12-03) */
/* Folders in Custom (issues #131 / #149, design B): the player writes /data/leonida-ee/radio/folders.txt (N, then
   k|songs|cover 0/1|name per folder) and covers/<k>.rgba (128x128 RGBA). The steps below make ONE picture for all
   folders, ours and pinned, with the current folder's cover (else the VI icon); the image hook hands it to the wheel.
   L3 with the wheel open on Custom = next folder (rc_pad): its cover is written into that picture (ip_folder_changed). */
static int fic_ready(void) {                 /* folders.txt written by the player this payload started */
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
                lg("Radio folders: last folder \"%s\" = folder %d", nm, k); break;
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
/* Step 1: hook and request in. The request block says what an earlier payload did in this game: its picture, its image and
   its helper (it sleeps until the pixels are in) are used, a request no text lookup took is made again. */
static void ic_start(void) {
    struct { uint32_t req, done; uint64_t img, tm, pcreate, tex; } ic = {0};
    uint8_t cave[RI_ICONHOOK_LEN], cur[RI_ICONHOOK_LEN];
    if (phys_rw(g_base + RI_IC, &ic, sizeof ic, 0)) return;
    if (ic.img && ic.done == 3) {
        g_ic = -1; g_ic_img = ic.img; g_ic_ui = ic.tex; g_ip_px = -1;
        if (!(g_ic_tex = ic_check_tex(ic.img, ic.tex))) return;
        g_ic = 2;
        lg("Radio icon: texture %llx from an earlier payload in this game", (unsigned long long)g_ic_tex); return;
    }
    uint64_t tm = ic_tm();
    if (!tm) return;                          /* the game's UI is not up yet: looked at again in 250 ms */
    g_ic = -1;
    if (!ic_cave_ours()) {
        if (phys_rw(g_base + RI_ICONHOOK, cur, sizeof cur, 0)) return;
        for (size_t i = 0; i < sizeof cur; i++) if (cur[i]) { lg("Radio icon: hook area 0x%x not free (older icon hook? restart the game): The Vault icon stays", RI_ICONHOOK); return; }
        hexb(RI_ICONHOOK_HEX, cave, RI_ICONHOOK_LEN);
        if (phys_rw(g_base + RI_ICONHOOK, cave, sizeof cave, 1) || !ic_cave_ours()) { lg("Radio icon: hook write failed"); return; }
    } else if (ic.img && ic.done == 1 && ic.req) {
        g_ic = ic.req == 3 ? 3 : 1; g_ic_t = now_ms(); g_ic_img = ic.img; g_ip_px = -1;
        lg("Radio icon: image %llx from an earlier payload in this game%s", (unsigned long long)ic.img, g_ic == 3 ? ", texture still pending" : "");
        return;
    }
    uint64_t pc = ic_libkernel("pthread_create"), us = ic_libkernel("sceKernelUsleep");
    if (!pc || !us) { lg("Radio icon: pthread_create %llx / sceKernelUsleep %llx missing: The Vault icon stays", (unsigned long long)pc, (unsigned long long)us); return; }
    uint64_t rt = ~0ull; rc_rd(tm + 0x48, &rt, 8);   /* log only: 0 = the helper makes the texture itself */
    memset(&ic, 0, sizeof ic); ic.req = 1; ic.tm = tm; ic.pcreate = pc;
    if (phys_rw(g_base + RI_ICONNEXT + 8, &us, 8, 1) || phys_rw(g_base + RI_IC, &ic, sizeof ic, 1) || names_site_icon(g_base, 1)) {
        lg("Radio icon: start failed (text lookup site not the payload's?): The Vault icon stays"); return;
    }
    g_ic = 1; g_ic_t = now_ms();
    lg("Radio icon: asking the game for a 128x128 image (site 0x%x -> 0x%x, texture manager %llx render thread %llx)", CAP_SITE, RI_ICONHOOK,
       (unsigned long long)tm, (unsigned long long)rt);
}
/* Step 2: the picture of the folder that plays into the game's image; 0 = done */
static int ic_fill(uint64_t img) {
    struct { uint32_t w, h; uint64_t pitch, size, data; } d = {0};
    uint64_t dp = 0, link = 0;
    if (!img || rc_rd(img + 0x38, &dp, 8) || !dp || rc_rd(dp, &d, sizeof d)) { lg("Radio icon: image %llx unreadable: The Vault icon stays", (unsigned long long)img); return -1; }
    if (d.w != 0x80 || d.h != 0x80 || d.pitch < 0x200 || d.pitch > 0x2000 || d.size < d.pitch * 128 || !d.data) {
        lg("Radio icon: image %llx is %ux%u pitch %llu size %llu data %llx: not used", (unsigned long long)img, d.w, d.h,
           (unsigned long long)d.pitch, (unsigned long long)d.size, (unsigned long long)d.data); return -1;
    }
    if (rc_rd(img + 0x10, &link, 8) || link) { lg("Radio icon: image %llx already has a texture %llx: not used", (unsigned long long)img, (unsigned long long)link); return -1; }
    int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
    static uint8_t row[512];
    const uint8_t *src = fic_pixels(g_fold);
    g_ip_px = g_fold;
    for (int r = 0; r < 128; r++) {               /* pixels BEFORE the texture is made from them */
        memcpy(row, src + r * 512, 512);
        if (bgra) for (int x = 0; x < 512; x += 4) { uint8_t t = row[x]; row[x] = row[x + 2]; row[x + 2] = t; }
        /* phys_rw, not kernel_proc_copyin: when the last row crosses into a new page, copyin zeroed the heap header
           right after the buffer and the game's allocator crashed later (console 2026-12-09) */
        if (phys_rw(d.data + (uint64_t)r * d.pitch, row, 512, 1)) { lg("Radio icon: pixel write failed at row %d", r); return -1; }
    }
    lg("Radio icon: our 128x128 picture in image %llx (data %llx pitch %llu%s)", (unsigned long long)img,
       (unsigned long long)d.data, (unsigned long long)d.pitch, bgra ? ", BGRA" : "");
    return 0;
}
/* every 250 ms (ri_tick) from Custom's set-up on, whether or not the wheel was opened: the picture is made before the
   wheel asks for it (the wheel takes it when it opens, not while it is open) */
static void ri_icon(void) {
    if (!RI_OWN_ICON) return;
    if (g_ic < 0 || !g_ri_iconkey) return;
    if (g_ic == 0) { if (g_fic_loaded) ic_start(); return; }   /* the folders say which picture: wait for ri_tick's fic_load */
    uint32_t done = 0;
    if (g_ic == 1) {
        uint32_t req = 3;
        phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (!done) return;                   /* no text lookup yet */
        names_site_icon(g_base, 0);
        g_ic = -1;
        phys_rw(g_base + RI_IC + 8, &g_ic_img, 8, 0);
        if (done != 1) { lg("Radio icon: the game made no image or helper thread (image %llx): The Vault icon stays", (unsigned long long)g_ic_img); return; }
        lg("Radio icon: image %llx made at a text lookup after %lld ms", (unsigned long long)g_ic_img, (long long)(now_ms() - g_ic_t));
        if (ic_fill(g_ic_img)) { req = 0; phys_rw(g_base + RI_IC, &req, 4, 1); return; }   /* the helper ends */
        if (phys_rw(g_base + RI_IC, &req, 4, 1)) { lg("Radio icon: texture request failed: The Vault icon stays"); return; }
        g_ic = 3; g_ic_t = now_ms();
        lg("Radio icon: asking our helper thread for the texture");
        return;
    }
    if (g_ic == 3) {
        phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (done != 3) return;               /* our helper is at it */
        g_ic = -1;
        phys_rw(g_base + RI_IC + 0x20, &g_ic_ui, 8, 0);
        uint64_t g = ic_check_tex(g_ic_img, g_ic_ui);
        if (!g) return;
        lg("Radio icon: texture %llx made in %lld ms, grcTexture %llx 128x128", (unsigned long long)g_ic_ui, (long long)(now_ms() - g_ic_t), (unsigned long long)g);
        g_ic_tex = g; g_ic = 2;
    }
}
/* Own VI icon v3 (runs/iconfix/ICONFIX.md, console 2026-12-03 crash): the old slot swap (ic_follow, removed) put OUR texture into the game's
   streaming icon slot; when the game unloads icons (area streaming, any time) its free 0x2C8330 -> 0x83F7600 frees the slot
   texture through the streaming pool and ours is not from it -> int 0x41 inside 0x83F7600. v3 never writes the slot: a hook
   in 0x37153D0 (UI image from icon key; site 0x37154B0 reads slot +0) hands OUR texture to the image wrap only when the
   key is Custom's (donor key), every other key and every free stays the game's own. Our texture gets one extra ref
   (+0x46) before the hook ever sees it, so no game release can free it. */
/* Own VI icon v3 / iconpick v2 (runs/iconhold/ICONHOLD.md): the hook at 0x37154B0 hands the wheel OUR picture for
   Custom's icon key, and the cave itself checks before every hand-out that our image still links our UI texture and
   our grcTexture is still pinned (refcount >= 2); otherwise the game's own texture is used. icon.c holds the image
   (+1 at [img+8]); the grcTexture gets +1 at [grc+0x46] before it is published. Nothing of ours is ever put into
   game-owned memory. The cave's table has room for 16 entries; our one picture is entry 0. */
#include "iconpick2.h"                      /* IP2_CAVE_LEN / IP2_CAVE_HEX (runs/iconhold, check_iconpick2.py ALL OK) */
#define IP_CAVE    0xE802D00u
#define IP_KEY     (IP_CAVE + 0x80)         /* u64 Custom's icon key (donor) */
#define IP_CUR     (IP_CAVE + 0x88)         /* u64 address of the entry handed out, 0 = off (game's own texture) */
#define IP_SEEN    (IP_CAVE + 0x90)         /* u32 seen | used | calls | refused (game writes) */
#define IP_LAST    (IP_CAVE + 0xA0)         /* u64 last key (game writes) */
#define IP_PINNED  (IP_CAVE + 0xA8)         /* u64 our grc after its pin (payload only) */
#define IP_ENT(k)  (IP_CAVE + 0xC0 + (k) * 0x18)   /* {u64 grc, u64 img, u64 uitex}: written once, then read-only */
#define IP_SIZE    0x240
_Static_assert(IP_ENT(FIC_MAX) - IP_CAVE == IP_SIZE, "folder icon table size");
#define IP_SITE    0x37154B0u
static const uint8_t IP_SITE_ORIG[8] = { 0x48, 0x8b, 0x31, 0x48, 0x85, 0xf6, 0x74, 0x28 };
static const uint8_t IP_SITE_NEW[8]  = { 0xe9, 0x4b, 0xd8, 0x0e, 0x0b, 0x90, 0x90, 0x90 };   /* jmp 0xE802D00; nop x3 */
static int g_ip, g_ip_rebuilds;             /* g_ip: 0 not yet, 1 hooked (cur 0), 2 ours in use, -1 off */

static int ip_install(void) {               /* as the iconfix version, with the v2 cave, 0x240 B checked free */
    uint8_t site[8], cave[IP2_CAVE_LEN], cur[IP_SIZE];
    hexb(IP2_CAVE_HEX, cave, IP2_CAVE_LEN);
    if (!g_own || phys_rw(g_base + IP_SITE, site, 8, 0) || phys_rw(g_base + IP_CAVE, cur, sizeof cur, 0)) return -1;
    if (!memcmp(site, IP_SITE_NEW, 8) && !memcmp(cur, cave, IP2_CAVE_LEN)) return 0;         /* earlier payload */
    if (memcmp(site, IP_SITE_ORIG, 8)) { lg("Radio icon: image site 0x%x is not original: The Vault icon stays", IP_SITE); return -2; }
    for (size_t i = 0; i < sizeof cur; i++) if (cur[i]) { lg("Radio icon: cave 0x%x not free (v1 cave from an older payload? restart the game): The Vault icon stays", IP_CAVE); return -2; }
    uint8_t wh = 0;
    if (rc_rd(g_base + RVA_TIMEFLAGS, &wh, 1) || (wh & 4)) return -1;
    uint64_t key = g_ri_iconkey;
    if (phys_rw(g_base + IP_KEY, &key, 8, 1) || phys_rw(g_base + IP_CAVE, cave, IP2_CAVE_LEN, 1) ||
        phys_rw(g_base + IP_CAVE, cur, IP2_CAVE_LEN, 0) || memcmp(cur, cave, IP2_CAVE_LEN)) { lg("Radio icon: cave write failed"); return -2; }
    if (phys_rw(g_base + IP_SITE, (void *)IP_SITE_NEW, 8, 1) || phys_rw(g_base + IP_SITE, site, 8, 0) || memcmp(site, IP_SITE_NEW, 8)) {
        phys_rw(g_base + IP_SITE, (void *)IP_SITE_ORIG, 8, 1); lg("Radio icon: site write failed"); return -2;
    }
    lg("Radio icon: image hook v2 in (site 0x%x -> 0x%x, key %llx, validator in the cave)", IP_SITE, IP_CAVE, (unsigned long long)g_ri_iconkey);
    return 0;
}
static int ip_alive(void) {
    uint16_t rc = 0;
    if (!g_ic_tex || ic_check_tex(g_ic_img, g_ic_ui) != g_ic_tex) return 0;   /* ic_check_tex logs a failure */
    return !rc_rd(g_ic_tex + 0x46, &rc, 2) && rc >= 1;
}
/* folder switch: copy the folder's 128x128 RGBA into OUR shown picture's pixel memory. Console 2026-12-04 (peeka /
   pokea): grcTexture +0x18 = pixel memory, linear RGBA, pitch 512, 64 KB, identical to the uploaded rows; a write shows
   at once even with the wheel open. Only our own pinned picture is written (validated first: alive, 128x128). */
static void ip_folder_changed(void) {
    if (g_ip != 2 || !ip_alive()) return;
    uint64_t g = g_ic_tex, mem = 0;
    /* console 2026-12-04: the pixel memory is not always 4 KB aligned (1061e2ac00), so instead of guessing from the
       address, check its CONTENT: first and last row must be exactly the pixels we put in (folder g_ip_px) */
    if (!tex_dims_ok(g, 1) || rc_rd(g + 0x18, &mem, 8) || mem < 0x100000000ull || (mem & 0xFF)) {
        lg("Radio folders: picture memory not found (%llx): icon stays", (unsigned long long)mem); return;
    }
    int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
    static uint8_t buf[128 * 512], want[512], got[512];
    /* g_ip_px first (-1 = the VI icon); then every other folder (console 2026-12-04: after a payload swap mid-game the
       shown picture still holds the folder the EARLIER payload wrote) */
    int hit = -2;
    for (int i = -1; i < g_fic_n && hit < -1; i++) {
        int k = i < 0 ? g_ip_px : i;
        if (i >= 0 && k == g_ip_px) continue;
        const uint8_t *old = fic_pixels(k); int ok = 1;
        for (int rr = 0; rr < 128 && ok; rr += 127) {
            memcpy(want, old + rr * 512, 512);
            if (bgra) for (int x = 0; x < 512; x += 4) { uint8_t t = want[x]; want[x] = want[x + 2]; want[x + 2] = t; }
            if (rc_rd(mem + (uint64_t)rr * 512, got, 512) || memcmp(want, got, 512)) ok = 0;
        }
        if (ok) hit = k;
    }
    if (hit < -1) { lg("Radio folders: memory %llx is not one of our pictures: icon stays", (unsigned long long)mem); return; }
    if (hit != g_ip_px) { lg("Radio folders: shown picture is folder %d (an earlier payload's), not %d", hit, g_ip_px); g_ip_px = hit; }
    const uint8_t *px = fic_pixels(g_fold);
    memcpy(buf, px, sizeof buf);
    if (bgra) for (size_t i = 0; i < sizeof buf; i += 4) { uint8_t t = buf[i]; buf[i] = buf[i + 2]; buf[i + 2] = t; }
    int r = phys_rw(mem, buf, sizeof buf, 1);    /* not kernel_proc_copyin (see the pixel writes in ic_fill) */
    if (!r) g_ip_px = g_fold;
    lg("Radio folders: folder %d picture written into the shown icon (%llx) rc %d", g_fold, (unsigned long long)mem, r);
}

/* back to "make our pictures again" (after the game's UI dropped them: only seen at the game's core shutdown so far) */
static void ip_rebuild(void) {
    uint64_t zero = 0; phys_rw(g_base + IP_CUR, &zero, 8, 1);   /* cave refuses from now on: The Vault icon */
    if (++g_ip_rebuilds > 2) { g_ip = -1; lg("Radio icon: pictures lost again: The Vault icon for this game"); return; }
    g_ic = 0; g_fic_loaded = 0; g_ic_tex = 0; g_ic_ui = 0; g_ic_img = 0;          /* old objects: left as they are (leak) */
    uint64_t z8 = 0; phys_rw(g_base + IP_PINNED, &z8, 8, 1);
    uint64_t zic[5] = {0}; phys_rw(g_base + RI_IC, zic, sizeof zic, 1);   /* else ic_start would take the OLD image (done 3) */
    g_ip = 1; lg("Radio icon: our pictures were dropped by the game's UI: making them again (%d)", g_ip_rebuilds);
}
static void ip_tick(void) {                 /* every 250 ms (ri_tick) */
    static int64_t t_log;
    if (g_ip < 0 || !g_ri_iconkey) return;
    if (g_ip == 0) { int r = ip_install(); if (r == -2) g_ip = -1; else if (!r) g_ip = 1; return; }
    if (g_ip == 1) {
        if (g_ic != 2 || !g_ic_tex) return;
        uint64_t pinned = 0; uint16_t rc = 0;   /* pin +1 at u16 [grc+0x46] BEFORE any game code can see the grc */
        phys_rw(g_base + IP_PINNED, &pinned, 8, 0);
        if (pinned != g_ic_tex) {
            if (rc_rd(g_ic_tex + 0x46, &rc, 2)) return;
            uint16_t rc1 = (uint16_t)(rc + 1);
            if (rc_wr(g_ic_tex + 0x46, &rc1, 2)) { lg("Radio icon: pin failed: The Vault icon stays"); g_ip = -1; return; }
            phys_rw(g_base + IP_PINNED, &g_ic_tex, 8, 1);
            lg("Radio icon: texture %llx refcount %u -> %u (pinned)", (unsigned long long)g_ic_tex, rc, rc1);
        }
        if (!ip_alive()) { g_ip = -1; return; }
        uint64_t ent[3] = { g_ic_tex, g_ic_img, g_ic_ui }, at = g_base + IP_ENT(0);   /* written before IP_CUR points at it */
        if (phys_rw(at, ent, sizeof ent, 1)) return;
        phys_rw(g_base + IP_CUR, &at, 8, 1); g_ip = 2;   /* ONE 8-byte store: the cave sees no picture or the whole entry */
        lg("Radio icon: picture ready, given to the image hook (validator in the cave)");
        if (g_ip_px != g_fold) ip_folder_changed();   /* L3 while it was made, or an earlier payload's picture */
        return;
    }
    uint64_t e = 0;                         /* g_ip == 2: the cave already refuses a dropped picture; we only rebuild */
    if (phys_rw(g_base + IP_CUR, &e, 8, 0) || !e) return;
    if (e != g_base + IP_ENT(0) || !ip_alive()) { ip_rebuild(); return; }
    if (now_ms() - t_log > 30000) {
        uint32_t c[4] = {0}; uint64_t last = 0; uint16_t rc = 0;
        t_log = now_ms(); phys_rw(g_base + IP_SEEN, c, 16, 0); phys_rw(g_base + IP_LAST, &last, 8, 0); rc_rd(g_ic_tex + 0x46, &rc, 2);
        lg("Radio icon: images for Custom %u (ours %u, refused %u), all icon images %u, last key %llx, our refcount %u",
           c[0], c[1], c[3], c[2], (unsigned long long)last, rc);
    }
}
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
        rc_rd(ro + 0xF98, &veh, 8) || rc_rd(ro + 0xF90, &em, 8) || rc_rd(g_base + RVA_TIMEFLAGS, tf, 2) ||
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
/* every 250 ms while the Custom radio is set up; 1 = inject test active (D3 is not used then) */
static int ri_tick(void) {
    if (!g_ri) ri_install();
    if (g_ri != 1) return 0;
    uint32_t ver = 0;
    if (!phys_rw(g_base + RADIO_STATE + 0x2C, &ver, 4, 0) && ver != RI_MAGIC) { lg("Radio inject: state was cleared: written again"); ri_state_write(); }
    ri_song();
    ri_stay();
    if (!g_fic_loaded && fic_ready()) fic_load();   /* the folders: L3 switches them with or without the tab */
    if (g_tab_ready) {                        /* name, label and icon borrow the tab's text lookup site */
        ri_label();
        ri_icon();
        ip_tick();
    }
    uint16_t id = 0xFFFF;
    if (g_ri_st && !rc_rd(g_ri_st + 8, &id, 2) && id != g_ri_target) {   /* the station's sound id (it can change) */
        g_ri_target = id; phys_rw(g_base + RADIO_STATE + 0x18, &g_ri_target, 4, 1);
        lg("Radio inject: target = Custom (station %llx) sound id %u", (unsigned long long)g_ri_st, id);
    }
    ri_keep_playable();
    ri_watch_leave();
    ri_watch_stall();
    ri_watch_level();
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
/* D3, every 250 ms (state 2, read only, fields pending validation): radio obj [RADIO_OBJECT] +0xF98 = player's vehicle
   (0 on foot), +0xF68 = that radio's station, byte +0x1008 = radio on. Play iff vehicle && station == clone && on. */
static void rc_fast(void) {
    if (!g_game || g_rc_state != 2) return;
    rc_cap_poll();
    if (ri_tick()) {                          /* inject test: the player always runs, the game decides where it is heard */
        if (!g_rc_play) { player_cmd("resume"); g_rc_play = 1; lg("Radio inject: player resume"); }
        return;
    }
    uint64_t obj = 0, veh = 0, cur = 0; uint8_t on = 0;
    rc_rd(g_base + RADIO_OBJECT, &obj, 8);
    if (obj) { rc_rd(obj + 0xF98, &veh, 8); rc_rd(obj + 0xF68, &cur, 8); rc_rd(obj + 0x1008, &on, 1); }
    int want = obj && veh && cur == g_base + RADIO_CLONE && on == 1, play = 0;
    static int64_t since;                     /* resume only after the condition held 1.0 s; pause at once */
    if (!want) since = 0; else if (!since) since = now_ms();
    play = want && now_ms() - since >= 1000;
    if (play != g_rc_play) {
        player_cmd(play ? "resume" : "pause");
        lg("Radio: D3 vehicle %llx, station %s, radio %s -> player %s", (unsigned long long)veh,
           cur == g_base + RADIO_CLONE ? "Custom" : "other", on == 1 ? "on" : "off", play ? "resume" : "pause");
        g_rc_play = play;
    }
}
#endif
