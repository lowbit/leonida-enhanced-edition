/* Leonida Enhanced Edition, the core for one version of Grand Theft Auto VI: everything done to a running game.
 * Based on VI-Patch 1.9.5 by ZiZc3 and its contributors (README.md).
 * Compiled once per folder in game/, which holds the patches, the addresses and the cave map of that version. The
 * objects share nothing but leonida.h; main.c hands a game to the core whose code windows match (run_game).
 */
#include <dirent.h>
#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/user.h>
#include <sys/mman.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "colorfilter.h"   /* before patches.h: Color filter types (PR #105, SoftCastleCode) */
#include "patches.h"
#include "this_build.h"
#include "leonida.h"
#include "phys_mem.h"
#include "proc_rw.h"

#define FPS       60

/* GTA opens its screen about 1-2 s after it starts and mounts its save test slot at about 8 s (console test 1). A game
   older than this is past both. */
#define GTA_STARTED_MS 10000
#define GTA_SAVE_MOUNT_MS 6000   /* the Close game fix written later than this may come after the save test mount */
/* 1 while the game being patched was already running when this payload started (loaded after GTA, or restarted
   mid-game) and had passed its start-up (GTA_STARTED_MS): its code is loaded, and whatever it does at start (open the
   screen, mount saves) has happened */
static int g_late;
/* ------------------------------------------------------------ config: /data/leonida-ee/settings.txt */
static int g_on[48];                 /* the settings this game was patched with */
static int g_cfg[48];                /* what settings.txt holds, i.e. the next game start (LEONIDA rows keep it) */
static int64_t g_cfg_mtime = -1, g_cfg_size = -1;   /* settings.txt's mtime and size when g_cfg was last read (cfg_follow) */
_Static_assert(sizeof GROUPS / sizeof GROUPS[0] <= 48, "g_on, seen and st hold 48 groups");
/* one settings.txt line: the group index and its value; -1 = no setting, -2 = a dropped VI-Patch feature, -3 = unknown
   (*k then names it) */
static int cfg_line(char *b, int n, int *val, const char **k) {
    char *eq = strchr(b, '=');
    if (b[0] == '#' || !eq) return -1;
    *eq = 0;
    char *s = b, *e = eq - 1;
    while (*s == ' ' || *s == '\t') s++;
    while (e >= s && (*e == ' ' || *e == '\t')) *e-- = 0;
    *k = s;
    if (!strcasecmp(s, "No Dynamic Gradient")) *k = "No Dark Edges";   /* old name from 1.6 test builds */
    if (dropped_key(*k)) return -2;
    *val = atoi(eq + 1) != 0;
    for (int i = 0; i < n; i++) if (!strcasecmp(*k, GROUPS[i].name)) return i;
    return -3;
}
/* settings.txt edited while the game runs (FTP): the LEONIDA start rows follow it through g_cfg, once a second. The
   game keeps what it was patched with (g_on); the next start reads the file again anyway. */
static void cfg_follow(int n) {
    struct stat st;
    if (stat(CFG, &st) || ((int64_t)st.st_mtime == g_cfg_mtime && (int64_t)st.st_size == g_cfg_size)) return;
    FILE *f = fopen(CFG, "r");
    if (!f) return;
    g_cfg_mtime = (int64_t)st.st_mtime; g_cfg_size = (int64_t)st.st_size;
    char b[256]; const char *k; int v = 0;
    while (fgets(b, sizeof b, f)) { int i = cfg_line(b, n, &v, &k); if (i >= 0) g_cfg[i] = v; }
    fclose(f);
}
/* The one default that is not the same in every version: settings.txt gets no line for it before the player sets it, or the
   version that ran first would decide for the other one. */
static int default_by_version(const struct pgroup *g) { return g->l == gX; }
static void load_config(int n) {
    static int logged_dropped;
    for (int i = 0; i < n; i++) g_on[i] = GROUPS[i].def;
    FILE *f = fopen(CFG, "r");
    if (!f) {
        f = fopen(CFG, "w");
        if (f) {
            fputs(CFG_HEAD, f);
            for (int i = 0; i < n; i++) if (!default_by_version(&GROUPS[i])) fprintf(f, "%s=%d\n", GROUPS[i].name, GROUPS[i].def);
            fclose(f);
        }
        lg("no config: wrote defaults to " CFG);
        return;
    }
    char b[256]; int seen[48] = {0}, lastnl = 1;
    while (fgets(b, sizeof b, f)) {
        size_t bl = strlen(b); lastnl = bl && b[bl - 1] == '\n';
        const char *k; int v = 0, i = cfg_line(b, n, &v, &k);
        if (i == -2 && !logged_dropped) lg("config: '%s' is not part of Leonida Enhanced: ignored", k);   /* once per payload run */
        if (i == -3) lg("config: unknown patch '%s'", k);
        if (i >= 0) { g_on[i] = v; seen[i] = 1; }
    }
    fclose(f);
    logged_dropped = 1;
    /* a newer payload has patches the file does not list yet: add them with their default */
    for (int i = 0; i < n; i++) {
        if (seen[i] || default_by_version(&GROUPS[i])) continue;
        if ((f = fopen(CFG, "a"))) {
            if (!lastnl) { fputc('\n', f); lastnl = 1; }
            fprintf(f, "%s=%d\n", GROUPS[i].name, GROUPS[i].def);
            fclose(f);
        }
        lg("config: added new patch line '%s=%d'", GROUPS[i].name, GROUPS[i].def);
    }
}

/* ------------------------------------------------------------ patching */
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
/* The LEONIDA tab's tables: read-only part (row records, strings, lists) in Leonida's own block,
   and its menu objects in the BSS tail. */
#define TAB_LO      0xE804EC0u
#define TAB_HI      0xE80B000u   /* caves:ignore: exclusive upper bound (src/port/tabrows.py TAB_END) */
/* A tab line in the bss tail is one of the menu objects (104 B: list links, the game's item vtable, two pointers into
   our row records) or a pointer list of them; the 2.0.0 rows' menu objects (104 B) are in the own block. The game links
   them into its settings menu, so it may write their other fields once the tab is used. Such a line is ours when every
   8-byte word that our bytes set to a pointer into our own areas (tab tables or bss tail) still holds it; another mod's
   data never carries those. Only for the tab group, whose lines are written with eboot base 0x400000 (patch_game
   refuses any other). */
static int tab_obj_ours(const struct pline *l, const uint8_t *cur, const uint8_t *nw) {
    if ((l->rva < BSS_TAIL_LO || l->rva + l->n > BSS_TAIL_HI) && (l->n != 104 || l->rva < TAB_LO || l->rva + l->n > TAB_HI))
        return 0;
    int sig = 0;
    for (uint32_t o = 0; o + 8 <= l->n; o += 8) {
        uint64_t v, c; memcpy(&v, nw + o, 8); memcpy(&c, cur + o, 8);
        uint64_t r = v - 0x400000u;
        if (v < 0x400000u || !((r >= TAB_LO && r < TAB_HI) || (r >= BSS_TAIL_LO && r < BSS_TAIL_HI))) continue;
        if (c != v) return 0;
        sig++;
    }
    return sig > 0;
}
/* Custom radio's "current track" site: the group's bytes jump to the notrack cave; once the radio runs, ri_song moves
   it on to RI_BLANK (0xE802400, own memory block). Both are ours (a payload restart mid-game finds the second). */
#if HAS_RADIO
#define RI_BLANK 0xE802400u   /* asm/blank2.asm */
static const uint8_t RI_BLANK_JMP[7] = { JMP5(NOTRACK_SITE, RI_BLANK), 0x90, 0x90 };
static int track_moved_on(const struct pline *l, const uint8_t *cur) { return l->rva == NOTRACK_SITE && l->n == 7 && !memcmp(cur, RI_BLANK_JMP, 7); }
#else
static int track_moved_on(const struct pline *l, const uint8_t *cur) { (void)l; (void)cur; return 0; }
#endif
static uint32_t g_odd_rva;    /* group_state: first line neither original nor ours (log of a mixed group) */
static int group_state(uint64_t base, const struct pgroup *g) {
    int orig = 0, done = 0;
    g_odd_rva = 0;
    for (int i = 0; i < g->n; i++) {
        static uint8_t cur[2048], o[2048], nw[2048];
        const struct pline *l = &g->l[i];
        hexb(l->orig, o, sizeof o); hexb(l->new_, nw, sizeof nw);
        if (phys_rw(base + l->rva, cur, l->n, 0)) return S_FAIL;
        if (!memcmp(cur, o, l->n)) orig++;
        else if (!memcmp(cur, nw, l->n) || (g->l == g_names && tab_obj_ours(l, cur, nw)) ||
                 (g->l == gCRG && track_moved_on(l, cur))) done++;
        else if (!g_odd_rva) g_odd_rva = l->rva;
    }
    return orig == g->n ? S_ORIG : done == g->n ? S_DONE : S_MIXED;
}
static int apply_group(uint64_t base, const struct pgroup *g) {
    for (int i = 0; i < g->n; i++) {           /* table order: caves first, then the jumps into them */
        static uint8_t nw[2048], chk[2048];
        const struct pline *l = &g->l[i];
        hexb(l->new_, nw, sizeof nw);
        if (phys_rw(base + l->rva, nw, l->n, 1) || phys_rw(base + l->rva, chk, l->n, 0) || memcmp(chk, nw, l->n)) {
            lg("  %s: write at rva %x FAILED", g->name, l->rva);
            return -1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------ FOV: /data/leonida-ee/fov.txt, applied live */
#define FOVCFG   DIR_ "/fov.txt"
#define FOV_MIN  30
#define FOV_MAX  400
static int keyis(const char *k, const char *w) {   /* case-insensitive prefix match (no strncasecmp import) */
    for (; *w; k++, w++) {
        char c = *k; if (c >= 'A' && c <= 'Z') c |= 0x20;   /* fold letters only ('_' | 0x20 broke "fov_fp") */
        if (c != *w) return 0;
    }
    return *k == '=' || *k == ' ' || *k == '	';              /* whole word: "fov" must not match "fov_fp" */
}
static int fov_clamp(int v) { return v < FOV_MIN ? FOV_MIN : v > FOV_MAX ? FOV_MAX : v; }
/* first-person percent for S+8, set by the LEONIDA > Camera > "First Person FOV" row (fpfov_tick, FP-FOV-ROW.md).
   100 = neutral: the cave leaves the game's own first-person FOV (Settings > Camera > First Person) as it is. */
static int g_fp_pct = 100;
static int fov_read(int *tp, int *fp) {
    FILE *f = fopen(FOVCFG, "r");
    if (!f) {
        if ((f = fopen(FOVCFG, "w"))) {
            fprintf(f, "# Leonida Enhanced third person FOV: percent of the normal view (100 = game), 30 to 400.\n"
                       "# Save the file and the view changes within about a second while you play.\n"
                       "# 100 = 80 deg wide, 120 = 90, 150 = 103, 200 = 118, 300 = 137, 400 = 147.\n"
                       "# First person FOV: the game's own slider (Settings > Camera > First Person), and on top of it\n"
                       "# Settings > LEONIDA > Camera > First Person FOV (wider range).\n"
                       "fov=100\n");
            fclose(f);
        }
        *tp = 100; *fp = fov_clamp(g_fp_pct);
        return 0;
    }
    char b[128]; int t = -1, p = -1;
    while (fgets(b, sizeof b, f)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        if (*k == '#') continue;
        if (keyis(k, "fov") && strchr(k, '=')) t = atoi(strchr(k, '=') + 1);
    }
    fclose(f);
    if (t <= 0) t = 100;
    p = g_fp_pct;                    /* first person: the LEONIDA row on top of the game's own FOV slider; 100 (row Off) = cave neutral */
    *tp = fov_clamp(t); *fp = fov_clamp(p);
    return 0;
}
static int g_cave, g_game, g_mem_t, g_mem_p;   /* g_mem = last value written to the game (0 = none) */
static pid_t g_pid; static uint64_t g_base;
/* HAS_DATA_LOOK (data_code.h of a version): a place without original bytes is written only when it holds what it should.
   Elsewhere these two are always 1 and cost nothing. */
#if HAS_DATA_LOOK
static int frame_data_ok(void) {                   /* FRAME_US 5 to 100 ms or not set yet, FRAMELOCK auto or 0 to 4 refreshes */
    uint32_t us = 0; uint8_t lock = 0;
    if (phys_rw(g_base + FRAME_US, &us, 4, 0) || phys_rw(g_base + FRAMELOCK, &lock, 1, 0)) { lg("frame time: not readable, left alone"); return 0; }
    if ((!us || (us >= 5000 && us <= 100000)) && (lock == 0xFF || lock <= 4)) return 1;
    lg("frame time: %x holds %u, %x holds 0x%02x, not a frame time and lock: left alone", FRAME_US, us, FRAMELOCK, lock);
    return 0;
}
static int bss_free(uint32_t rva, uint32_t n) {    /* our place in the bss tail before its first use: zeros */
    uint8_t b[64] = {0};
    if (n > sizeof b || phys_rw(g_base + rva, b, n, 0)) { lg("our place at %x: not readable", rva); return 0; }
    for (uint32_t i = 0; i < n; i++) if (b[i]) { lg("our place at %x: not free (byte %u is 0x%02x)", rva, i, b[i]); return 0; }
    return 1;
}
#else
static int frame_data_ok(void) { return 1; }
static int bss_free(uint32_t rva, uint32_t n) { (void)rva; (void)n; return 1; }
#endif
static int fov_write(int t, int p) {               /* two u32 writes + read back; 0 = ok */
    uint32_t vt = (uint32_t)t, vp = (uint32_t)p, ct = 0, cp = 0;
    if (!g_cave) return -1;
    int r = phys_rw(g_base + FOV_S, &vt, 4, 1) | phys_rw(g_base + FOV_SFP, &vp, 4, 1);
    phys_rw(g_base + FOV_S, &ct, 4, 0); phys_rw(g_base + FOV_SFP, &cp, 4, 0);
    if (r || ct != vt || cp != vp) { lg("FOV: write FAILED (rc %d, read back %u/%u)", r, ct, cp); return -1; }
    g_mem_t = t; g_mem_p = p;
    return 0;
}

/* ------------------------------------------------------------ own memory block (src/caves.map)
   The eboot caves are full, so mods that only the payload installs live in a block mapped into the game right after
   the eboot image: RVA 0xE800000, in rel32 reach of every hook site,
   so caves keep their 5-byte jmps. The game makes it itself: a one-shot loader (asm/ownload.asm) on the CPad::Update
   site calls the game's own libkernel mmap (MAP_FIXED | MAP_EXCL, RWX) from the pad thread, then the site is put
   back. Then every page is written once so phys_rw finds it.
   Console, 2026-12-02: a block made by ptrace from a stopped game thread worked, but the next
   save load never finished (black screen), with or without the block kept: the hijacked thread was left broken.
   Made once the game has finished starting (own_tick: timecycle modifier table loaded and stable, i.e. main menu).
   A payload sent again while the game runs finds the block and keeps it if it is proven to run code (OWN_MARK). */
#define OWN_RVA   0xE800000u
#define OWN_SZ    0x40000u
#define OWN_TEST  0xE83F000u                  /* exec test stub (13 B), its counter at +0x100 (last page of the block) */
#define OWN_MARK  0xE83F200u                  /* u64 OWN_MAGIC: written only after a passed exec test in this game */
#define OWN_MAGIC 0x4b4f4b434f4c424full       /* "OBLOCKOK" */
static const uint8_t OL_ORIG[7] = { 0x83, 0xbb, 0xb0, 0x05, 0x00, 0x00, 0x00 };   /* cmp dword [rbx+0x5b0], 0 */
static int g_own;                             /* 1 = the block is in this game process */
static int g_tab_ready, g_stations_ready;     /* corresponding group confirmed in this game */
static int g_own_pending;                     /* 1 = not made yet: own_tick waits for the game to finish starting, or retries */
static int g_own_tries;                       /* tries made for this game (own_tick); 0 = the game has not finished starting */
static int64_t g_own_retry_at;                /* own_tick: next try (backoff) */
static int g_own_mapped;                      /* 1 = our loader mapped the block in this game: the steps after the mmap are left */
static int g_own_claimed;                     /* 1 = the pad thread took the last mmap call but had not finished it in 5 s */
#define OWN_TRIES 6                           /* the first try and 5 more, 1, 2, 4, 8 and 16 s apart: about 30 s */
#define OWN_LATER (-1)                        /* own_load / own_ensure: not now, try again */
#define OWN_NEVER (-2)                        /* own_load: the site or the loader cave is not ours to use */
#define OWN_HUNG  (-3)                        /* own_load: the pad thread took the call and had not returned after 5 s */
/* own_ensure can wait for seconds (loader calls, mprotect tries) while game_loop's 50 ms check does not run: before
   every write and in every wait it checks that the game is still the same process, so it never writes through the
   page tables of a game that closed (review 2b S2). game_loop sees g_own_gone and resets. */
static int g_own_gone;
static int g_ol_taken;   /* another mod's code is in the loader's place (cleared with g_own) */
static int own_gone(pid_t pid) {
    if (!g_own_gone && proc_cr3(pid) != g_cr3) { g_own_gone = 1; lg("The game closed or changed while Leonida wrote to it: stopped"); }
    return g_own_gone;
}
/* the CPad::Update site is code the pad thread runs every frame: written only with the game's threads stopped */
static int own_site_write(pid_t pid, uint64_t a, const void *b, size_t n) {
    if (own_gone(pid) || kill(pid, SIGSTOP)) return -1;
    usleep(10000);                                             /* a moment for every thread to reach the stop */
    int r = own_gone(pid) ? -1 : phys_rw(a, (void *)b, n, 1);
    kill(pid, SIGCONT);                                        /* always after a stop, also when the game is gone */
    return r;
}
/* one call fn(OWN, OWN_SZ, prot, flags, -1, 0) through the loader on the pad thread (fn = mmap, or the exec test);
   0 = the game ran it (*res = rax), else OWN_LATER / OWN_NEVER / OWN_HUNG */
static int own_load(pid_t pid, uint64_t base, uint64_t mm, uint32_t prot, uint64_t *res) {
    uint8_t cave[sizeof OL_HEX / 2], cur[sizeof cave], site[7];
    int n = hexb(OL_HEX, cave, sizeof cave);
    uint8_t jmp[7] = { 0xe9, 0, 0, 0, 0, 0x90, 0x90 }; int32_t rel = (int32_t)(OL_CAVE - (OL_SITE + 5)); memcpy(jmp + 1, &rel, 4);
    if (phys_rw(base + OL_SITE, site, 7, 0)) { lg("Own block: pad site %x not readable", OL_SITE); return OWN_LATER; }
    if (memcmp(site, OL_ORIG, 7) && memcmp(site, jmp, 7)) {   /* our jump: an earlier try could not put the site back */
        lg("Own block: pad site %x is not original (an older Gyro aim or another tool): no block", OL_SITE); return OWN_NEVER;
    }
    if (phys_rw(base + OL_CAVE, cur, (size_t)n, 0)) { lg("Own block: loader cave %x not readable", OL_CAVE); return OWN_LATER; }
    for (int i = 0; i < n; i++) if (cur[i] && cur[i] != cave[i]) { lg("Own block: loader cave %x not free", OL_CAVE); g_ol_taken = 1; return OWN_NEVER; }
    struct { uint64_t fn; uint32_t req, prot; uint64_t res; } st = { mm, 0, prot, 0 };
    uint32_t req = 1;
    if (own_gone(pid)) return OWN_LATER;
    if (phys_rw(base + OL_CAVE, cave, (size_t)n, 1) || phys_rw(base + OL_S, &st, sizeof st, 1) ||
        phys_rw(base + OL_S + 8, &req, 4, 1)) { lg("Own block: loader write failed"); return OWN_LATER; }
    if (own_site_write(pid, base + OL_SITE, jmp, 7)) {
        int e = errno;                                         /* the failed write's, not the restore's */
        if (own_gone(pid)) return OWN_LATER;
        own_site_write(pid, base + OL_SITE, OL_ORIG, 7); lg("Own block: pad site write failed (errno %d)", e); return OWN_LATER;
    }
    int64_t t0 = now_ms();
    while (now_ms() - t0 < 5000 && !own_gone(pid) && !phys_rw(base + OL_S + 8, &req, 4, 0) && req != 2) usleep(10000);
    if (own_gone(pid)) return OWN_LATER;
    if (own_site_write(pid, base + OL_SITE, OL_ORIG, 7)) lg("Own block: pad site not put back (the loader stays idle there)");
    usleep(100000);                                            /* let threads already inside get out */
    if (own_gone(pid) || phys_rw(base + OL_S + 8, &req, 4, 0)) return OWN_LATER;
    if (req == 1) { uint32_t z = 0; phys_rw(base + OL_S + 8, &z, 4, 1); }
    if (req != 2) {
        lg("Own block: the pad thread did not run the loader (state %u, %lld ms)", req, (long long)(now_ms() - t0));
        return req == 3 ? OWN_HUNG : OWN_LATER;               /* 3 = taken, not finished: its result may still come */
    }
    phys_rw(base + OL_S + 16, res, 8, 0);
    lg("Own block: pad thread called %llx (prot %u) -> %llx (%lld ms)", (unsigned long long)mm, prot, (unsigned long long)*res, (long long)(now_ms() - t0));
    return 0;
}
/* kernel_mprotect walks the game's map entry tree without the map lock (SDK crt/kernel.c, kernel_get_vmem_entry), and
   the game reshapes that tree whenever it maps or unmaps memory: a walk that meets a change in progress fails (console
   test 2, L3: once in 13 launches, while the game set up its save data). A moment later it finds the entry. */
static int own_protect(pid_t pid, uint64_t blk) {
    for (int i = 0, wait = 20; ; i++, wait *= 2) {
        if (own_gone(pid)) return -1;
        errno = 0;
        lg_step("Own block: kernel_mprotect now");
        int mp = kernel_mprotect(pid, (intptr_t)blk, OWN_SZ, PROT_READ | PROT_WRITE | PROT_EXEC);
        if (!mp) { if (i) lg("Own block: kernel_mprotect worked on try %d", i + 1); return 0; }
        lg("Own block: kernel_mprotect try %d of 5 failed (rc %d, errno %d)", i + 1, mp, errno);
        if (i == 4) return -1;
        usleep((useconds_t)wait * 1000);
    }
}
static int lines_in_own(const struct pline *l, int n) {
    for (int i = 0; i < n; i++) if (l[i].rva >= OWN_RVA && l[i].rva < OWN_RVA + OWN_SZ) return 1;
    return 0;
}
static int in_own(const struct pgroup *g) { return lines_in_own(g->l, g->n); }
/* 1 = block ready, 0 = not (mods in it are skipped), OWN_LATER = not now: own_tick tries again with a backoff */
static int own_ensure(pid_t pid, uint64_t base) {
    static uint8_t page[0x4000];
    uint64_t blk = base + OWN_RVA, mm = 0, r = (uint64_t)-1;
    int touch = 1;                                /* 0 = an earlier run's block: its pages are present, its content kept */
    g_own = 0; g_own_gone = 0; g_ol_taken = 0;
    if (!g_own_mapped) {
        /* an earlier payload run made it: every page of the block is present (written once at creation). Checked with
           the page walk: kernel_proc_copyout also "succeeds" on an unmapped address (console, 2026-12-02). */
        int present = 1; uint8_t b;
        for (uint64_t o = 0; o < OWN_SZ && present; o += sizeof page) present = !phys_rw(blk + o, &b, 1, 0);
        if (present) {
            /* present is not proof that it runs code: the earlier run may have touched it after every mprotect failed
               (review 2b S1). Trusted only with the mark its exec test left, or with an earlier run's mod in place
               (hooks of the running game already jump into it); otherwise mprotect and exec test again. */
            uint64_t mk = 0; int used = 0;
            phys_rw(base + OWN_MARK, &mk, 8, 0);
            for (int i = 0; mk != OWN_MAGIC && !used && i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++)
                used = in_own(&GROUPS[i]) && group_state(base, &GROUPS[i]) == S_DONE;
            if (mk == OWN_MAGIC) {                /* it ran code in this game: no need for another kernel_mprotect */
                lg("Own block: already in the game at %llx, exec test passed in an earlier run", (unsigned long long)blk);
                return g_own = 1;
            }
            if (used) {
                int mp = own_protect(pid, blk);   /* only a second hand here */
                if (own_gone(pid)) return OWN_LATER;
                lg("Own block: already in the game at %llx, an earlier run's mod runs from it (mprotect %d)", (unsigned long long)blk, mp);
                return g_own = 1;
            }
            lg("Own block: already in the game at %llx, never proven executable: mprotect and exec test again", (unsigned long long)blk);
            touch = 0;
        } else {
            if (g_own_claimed) {                      /* the last try's mmap call was still running: its result now */
                uint32_t req = 0;
                if (phys_rw(base + OL_S + 8, &req, 4, 0)) return OWN_LATER;
                if (req == 3) { lg("Own block: the pad thread is still in the earlier mmap call"); return OWN_LATER; }
                g_own_claimed = 0;
                if (req == 2) { phys_rw(base + OL_S + 16, &r, 8, 0); lg("Own block: the earlier mmap call returned %llx", (unsigned long long)r); }
            }
            if (r != blk) {
                static const char *const kl[] = { "libkernel.sprx", "libkernel_web.sprx", "libkernel_sys.sprx" };
                uint32_t h;
                for (int i = 0; i < 3 && !mm; i++) if (!kernel_dynlib_handle(pid, kl[i], &h) && h) mm = (uint64_t)kernel_dynlib_dlsym(pid, h, "mmap");
                if (!mm || (int64_t)mm < 0) { lg("Own block: libkernel's mmap not found yet"); return OWN_LATER; }
                lg_step("Own block: mmap by the pad thread now");
                int lr = own_load(pid, base, mm, PROT_READ | PROT_WRITE | PROT_EXEC, &r);
                if (lr == OWN_HUNG) g_own_claimed = 1;
                if (lr) return lr == OWN_NEVER ? 0 : OWN_LATER;
                if (r != blk) {                       /* RWX refused: RW, then kernel_mprotect */
                    lg("Own block: RWX mmap refused (%llx): RW + kernel_mprotect", (unsigned long long)r);
                    lr = own_load(pid, base, mm, PROT_READ | PROT_WRITE, &r);
                    if (lr == OWN_HUNG) g_own_claimed = 1;
                    if (lr) return lr == OWN_NEVER ? 0 : OWN_LATER;
                }
            }
            if (r != blk) { lg("Own block: mmap at %llx gave %llx: mods in the block are off", (unsigned long long)blk, (unsigned long long)r); return 0; }
            g_own_mapped = 1;                     /* from here a retry starts at the mprotect: a second mmap would fail */
        }
    }
    int mp = own_protect(pid, blk);               /* always: RWX from mmap may not be executable */
    if (own_gone(pid)) return OWN_LATER;
    int wr = 0, pr = 0;
    uint32_t chk = 0;
    if (touch) {
        lg_step("Own block: first writes now");
        memset(page, 0, sizeof page);
        for (uint64_t o = 0; o < OWN_SZ; o += sizeof page) wr |= proc_rw(pid, blk + o, page, sizeof page, 1);
        chk = 1;                                  /* touched even when mprotect failed: a payload restart then finds the block */
        pr = phys_rw(blk + OWN_SZ - 4, &chk, 4, 0);
    }
    lg("Own block: %llx..%llx (RVA %x), mprotect %d, touch %d, phys_rw %d", (unsigned long long)blk,
       (unsigned long long)(blk + OWN_SZ), OWN_RVA, mp, wr, pr);
    if (mp || wr || pr || chk) return OWN_LATER;
    /* exec test: the pad thread runs a stub from the block (mov eax, MAGIC; lock inc dword [counter]; ret) before any
       mod is put there. A crash right after "exec test" in the log = the block's pages are not executable. Only a
       passed test writes the proof mark that a payload restart in this game trusts. */
    static const uint8_t T[] = { 0xb8, 0x32, 0x50, 0x49, 0x56, 0xf0, 0xff, 0x05, 0xf4, 0x00, 0x00, 0x00, 0xc3 };
    uint64_t ta = base + OWN_TEST, tr = 0; uint32_t cnt = 0;
    if (own_gone(pid) || phys_rw(ta, (void *)T, sizeof T, 1) || phys_rw(ta + 0x100, &cnt, 4, 1)) return OWN_LATER;
    lg_step("Own block: exec test now");
    int lr = own_load(pid, base, ta, 0, &tr);
    if (lr == OWN_LATER) return OWN_LATER;                   /* the stub did not run: nothing learned, again */
    if (lr || phys_rw(ta + 0x100, &cnt, 4, 0) || (uint32_t)tr != 0x56495032u || cnt != 1) {
        lg("Own block: exec test FAILED (rc %d, rax %llx, counter %u): mods in the block are off", lr, (unsigned long long)tr, cnt); return 0;
    }
    uint64_t mk = OWN_MAGIC;
    if (own_gone(pid)) return OWN_LATER;
    if (phys_rw(base + OWN_MARK, &mk, 8, 1)) lg("Own block: proof mark not written (a payload restart will test the block again)");
    lg_step("Own block: exec test OK (code in the block runs on the pad thread)");
    return g_own = 1;
}

static uint64_t settings_obj(void) {
    uint64_t p = 0, o = 0;
    if (phys_rw(g_base + GAME_SETTINGS, &p, 8, 0) || !p || phys_rw(p + 8, &o, 8, 0)) return 0;
    return o;
}
static int row_here(uint32_t rva, uint32_t key) { uint32_t w = 0; return !phys_rw(g_base + rva, &w, 4, 0) && w == key; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }

/* ---- LEONIDA tab ON/OFF rows (own rows, OWNTAB.md W3): value byte in our bss, the game never saves it.
   First sight: the row shows the patch's current state (settings.txt). Then a change of the row switches the patch live
   with live_write (caves first; sites with the game stopped; off puts back only the sites, so a cave the game may be in
   stays): No Vignette = one byte per site (je -> jo, same target), No Dark Edges = load addresses only. */
struct vtog { uint32_t title_rva; const char *key; uint32_t val_rva; const struct pline *l; int n; const struct pline *alt; int altn; const char *name; int cfg; };
static const struct vtog TOG[] = {
    { OWNTOG_TITLE_0, "vip_no_vignette",   OWNTOG_VAL_0, ROW_LINES(g3), ROW_LINES(g3_xml), "No Vignette", 0 },
    { OWNTOG_TITLE_1, "vip_no_dark_edges", OWNTOG_VAL_1, ROW_LINES(gD), NULL, 0, "No Dark Edges", 0 },
    { OWNTOG_TITLE_2, "vip_no_dof",        OWNTOG_VAL_2, ROW_LINES(g4), NULL, 0, "No depth of field", 0 },
    { OWNTOG_TITLE_3, "vip_no_lens_flare", OWNTOG_VAL_3, gL, LENS_LINES, NULL, 0, "No lens flare", 0 },   /* + the force lines (nb_force) */
    { OWNTOG_TITLE_7, "vip_no_motion_blur", OWNTOG_VAL_7, ROW_LINES(gMB), NULL, 0, "No Motion Blur", 0 },
    { OWNTOG_TITLE_8, "vip_no_bloom",       OWNTOG_VAL_8, ROW_LINES(gNB), NULL, 0, "No Bloom", 0 },
    { OWNTOG_TITLE_17, "vip_no_cam_shake",  OWNTOG_VAL_17, ROW_LINES(gCS), NULL, 0, "No Camera Shake", 0 },
    { OWNTOG_TITLE_11, "vip_gyro",         OWNTOG_VAL_11, gGY + 1, N_LINES(gGY) - 1, NULL, 0, "Gyro aim", 0 },   /* code + site only (constants: gy_tick) */
    { OWNTOG_TITLE_6, "vip_skip_logos",    OWNTOG_VAL_6, ROW_LINES(g5), NULL, 0, "Skip intro logos", 1 },   /* start only: saved to settings.txt */
};
#define NTOG (int)(sizeof TOG / sizeof TOG[0])
static int g_tog_last[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
#include "live_code.h"
#if HAS_RADIO
#include "names_site.h"
#endif
#include "left_out.h"
#include "cave_guard.h"
#include "log_check.h"
static int nocase_n(const char *a, const char *b, size_t n) {   /* no strncasecmp import on the PS5 */
    for (size_t i = 0; i < n; i++) { char x = a[i], y = b[i]; if (x >= 'A' && x <= 'Z') x |= 0x20; if (y >= 'A' && y <= 'Z') y |= 0x20; if (x != y || !x) return 0; }
    return 1;
}
/* rewrite one "name=v" line of one of the payload's own files (settings.txt, fov.txt; other lines are copied as they are) */
static int file_set(const char *path, const char *name, int v) {
    static char in[16384], out[17000]; size_t n = 0, o = 0; int found = 0;
    FILE *f = fopen(path, "r");
    if (f) { n = fread(in, 1, sizeof in - 1, f); fclose(f); }
    in[n] = 0;
    for (char *l = in; *l; ) {
        char *e = strchr(l, '\n'); size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        char *k = l; while (*k == ' ' || *k == '\t') k++;
        size_t nl = strlen(name);
        if (*k != '#' && nocase_n(k, name, nl)) {
            char *q = k + nl; while (*q == ' ' || *q == '\t') q++;
            if (*q == '=') { o += (size_t)snprintf(out + o, sizeof out - o, "%s=%d\n", name, v); found = 1; l += len; continue; }
        }
        if (o + len < sizeof out) { memcpy(out + o, l, len); o += len; }
        l += len;
    }
    if (!found) { if (o && out[o - 1] != '\n') out[o++] = '\n'; o += (size_t)snprintf(out + o, sizeof out - o, "%s=%d\n", name, v); }
    char tmp[160];                       /* first whole next to it: a full disk must not cost the player's settings */
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(f = fopen(tmp, "w"))) return -1;
    int r = fwrite(out, 1, o, f) != o;
    r |= fclose(f) != 0;
    if (!r && !rename(tmp, path)) return 0;
    unlink(tmp);
    return -1;
}
static int cfg_set(const char *name, int v) { return file_set(CFG, name, v); }
static void tog_tick(void) {
    for (int i = 0; i < NTOG; i++) {
        const struct vtog *t = &TOG[i];
        int group = cfg_index(t->name);
        if (group < 0 || !supported_setting(&GROUPS[group])) continue;
        if (!row_here(t->title_rva, joaat_l(t->key))) { g_tog_last[i] = -1; continue; }
        if (g_own_pending && lines_in_own(t->l, t->n)) {          /* Gyro aim: its code goes in the own block, made first */
            if (g_tog_last[i] != -2) { lg("%s row: waits for the own memory block", t->name); g_tog_last[i] = -2; }   /* once per menu visit */
            continue;
        }
        if (t->cfg) {                                                          /* start-only patch: the row = settings.txt */
            int gi = group;
            uint8_t v = 0;
            if (g_tog_last[i] < 0) { v = (uint8_t)g_cfg[gi]; phys_rw(g_base + t->val_rva, &v, 1, 1); g_tog_last[i] = g_cfg[gi]; continue; }
            if (phys_rw(g_base + t->val_rva, &v, 1, 0)) continue;
            if ((v != 0) == g_tog_last[i]) {                               /* settings.txt edited meanwhile: follow it */
                if (g_cfg[gi] != g_tog_last[i]) { v = (uint8_t)g_cfg[gi]; if (!phys_rw(g_base + t->val_rva, &v, 1, 1)) g_tog_last[i] = g_cfg[gi]; }
                continue;
            }
            g_tog_last[i] = v != 0; g_cfg[gi] = v != 0;
            int r = cfg_set(t->name, v != 0);
            check_row(t->name, v ? "on" : "off");
            lg("%s row: %s from the next game start%s", t->name, v ? "on" : "off", r ? " (settings.txt NOT written)" : "");
            if (!r) notify("%s %s from the next game start", t->name, v ? "on" : "off");
            continue;
        }
        int st = live_state(t->l, t->n), on = st == 1;   /* 1 on, 0 off (caves a row left stay), -1 neither */
        if (t->alt && live_state(t->alt, t->altn) == 1) on = 1;                /* settings.txt form of the patch */
        uint8_t v = 0;
        if (g_tog_last[i] < 0) { v = (uint8_t)on; phys_rw(g_base + t->val_rva, &v, 1, 1); g_tog_last[i] = on; continue; }
        if (phys_rw(g_base + t->val_rva, &v, 1, 0)) continue;
        int want = v != 0;
        if (want == g_tog_last[i]) continue;
        g_tog_last[i] = want;
        if (want == on) continue;
        int r, shared = t->l == gNB || t->l == gL;
        if (want && st) r = -1;
        else if (want && t->l == gNB) {                                     /* force lines before the slot call */
            r = nb_force(1) || live_write(t->l, t->n, 1);
            if (r) nb_force(0);                                              /* out again unless No lens flare is on */
        } else if (want) {
            r = live_write(t->l, t->n, 1);
            if (!r && shared && nb_force(1)) { live_write(t->l, t->n, 0); r = -1; }   /* lens lines out again */
        }
        else if (st == 1) r = live_write(t->l, t->n, 0) | (shared ? nb_force(0) : 0);
        else r = live_write(t->alt, t->altn, 0);                              /* settings.txt form: back to the originals */
        lg("%s row: %s%s", t->name, want ? "on" : "off", r ? " (FAILED: bytes not as expected)" : "");
        if (r) notify("%s: not switched fully (see payload.log); starting GTA again clears it", t->name);
        if (!r) {
            notify("%s %s", t->name, want ? "on" : "off");
            check_row(t->name, want ? "on" : "off");
            int gi = cfg_index(t->name);                                         /* keep it for the next start too */
            if (gi >= 0) g_on[gi] = want;
            if (gi >= 0 && g_cfg[gi] != want) { g_cfg[gi] = want; if (cfg_set(t->name, want)) lg("  settings.txt NOT written"); }
        }
    }
}
/* ---- Ultrawide row (0 off, 1 = 21:9, 2 = 32:9), switched live. The aspect is an immediate in the UW cave (two copies);
   the shared projection hook 0x173A35C is pointed at the UW cave or back at the FOV cave (rel32 only). Only the first
   switch-on of a session installs the cave (not running yet) and the 8-byte site 0x97C05C (one instruction -> jmp).
   Off = 16:9 (neutral). Everything after the cave is written with the game stopped. */
static int g_uw_last = -1;
static int32_t rel5(uint32_t site, uint32_t to) { return (int32_t)(to - (site + 5)); }
static void uw_tick(void) {
    if (!row_here(OWNTOG_TITLE_5, joaat_l("vip_ultrawide"))) { g_uw_last = -1; return; }
    uint8_t s[8]; int32_t rel = 0; uint32_t imm = 0, v = 0;
    if (phys_rw(g_base + UW_SITE, s, 8, 0) || phys_rw(g_base + UW_CAVE + 0x11, &imm, 4, 0)) return;
    memcpy(&rel, s + 1, 4);
    int to_uw = s[0] == 0xE9 && rel == rel5(UW_SITE, UW_CAVE);
    int cur = to_uw ? (imm == UW_ASP[2] ? 2 : imm == UW_ASP[1] ? 1 : 0) : 0;
    if (g_uw_last < 0) { v = (uint32_t)cur; phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 1); g_uw_last = cur; return; }
    if (phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 0)) return;
    if (v > 2) { v = 2; phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 1); }
    if ((int)v == g_uw_last) return;
    if (uw_cave_state(g_base) == S_MIXED) {            /* cave_guard.h took our hooks out: nothing of ours goes in there */
        v = 0; g_uw_last = phys_rw(g_base + OWNTOG_VAL_5, &v, 4, 1) ? -1 : 0;
        lg("Ultrawide row: another mod's code is in its place");
        notify("Ultrawide: not available, another mod's code is in its place. Restart GTA VI without it to use Ultrawide.");
        return;
    }
    g_uw_last = (int)v;
    if ((int)v == cur) return;
    int r = 0; uint32_t a = UW_ASP[v];
    if (v && lines_state(&gW21[0], 1) == S_ORIG) r = lines_write(&gW21[0], 1, 1);          /* cave (not running yet) */
    if (!r && game_stop()) r = -1;                     /* the rest is code the game may be running: written with it stopped */
    else if (!r) {
        r |= phys_rw(g_base + UW_CAVE + 0x11, &a, 4, 1) | phys_rw(g_base + UW_CAVE + 0x3F, &a, 4, 1);   /* off: 16:9 = neutral */
        if (v) {
            if (lines_state(&gW21[2], 1) == S_ORIG) r |= lines_write(&gW21[2], 1, 1);      /* aspect site 0x97C05C, once */
            if (!to_uw) {
                if (s[0] == 0xE9) { int32_t nr = rel5(UW_SITE, UW_CAVE); r |= phys_rw(g_base + UW_SITE + 1, &nr, 4, 1); }
                else r |= lines_write(&gW21[1], 1, 1);
            }
        } else if (lines_state(gV, 2) == S_DONE) { int32_t nr = rel5(UW_SITE, FOV_HOOK); r |= phys_rw(g_base + UW_SITE + 1, &nr, 4, 1); }
        else r |= lines_write(&gW21[1], 1, 0);
        game_cont();
    }
    static const char *UWN[3] = { "off", "21:9", "32:9" };
    lg("Ultrawide row: %s%s", UWN[v], r ? " (FAILED)" : "");
    if (!r) {
        notify("Ultrawide %s", UWN[v]);
        check_row("Ultrawide", UWN[v]);
        int i21 = cfg_index("Ultrawide 21:9"), i32 = cfg_index("Ultrawide 32:9");   /* keep it for the next start too */
        if (i21 >= 0) g_on[i21] = v == 1;
        if (i32 >= 0) g_on[i32] = v == 2;
        if (i21 >= 0 && g_cfg[i21] != (v == 1)) { g_cfg[i21] = v == 1; cfg_set("Ultrawide 21:9", v == 1); }
        if (i32 >= 0 && g_cfg[i32] != (v == 2)) { g_cfg[i32] = v == 2; cfg_set("Ultrawide 32:9", v == 2); }
    }
}
/* ---- LEONIDA > Camera > "First Person FOV" (own uint row 0..74, value u32 in our bss, the game never saves it; FP-FOV-ROW.md).
   0 = Off: S+8 = 100, the FOV cave leaves the first-person view alone, only the game's own First Person > Field of View
   setting counts. 1..74 -> 30 + 5*v percent (14 = 100 %, 35..400 %), the same mapping as the old third-person row.
   The cave multiplies tan(FOV/2) of the FINAL first-person camera FOV, i.e. after the game applied its own slider, so the
   two stack (game slider = base, row = zoom on top) and nobody writes the other's value: they cannot fight.
   The value is kept in /data/leonida-ee/fpfovrow.txt (no file = 0 = Off) and put back into the row at first sight. */
#define FPFOV_MAX  74u
#define FPFOV_FILE DIR_ "/fpfovrow.txt"
static int g_fpfov_last = -1;
static uint32_t fpfov_saved(void) {
    FILE *m = fopen(FPFOV_FILE, "r"); int s = 0;
    if (m) { if (fscanf(m, "%d", &s) != 1) s = 0; fclose(m); }
    return s < 0 || s > (int)FPFOV_MAX ? 0u : (uint32_t)s;
}
static void fpfov_save(uint32_t s) { FILE *m = fopen(FPFOV_FILE, "w"); if (m) { fprintf(m, "%u\n", s); fclose(m); } }
static void fpfov_log(const char *what, uint32_t v) {
    uint64_t obj = settings_obj(); uint32_t gf = 0xffffffffu, gv = 0xffffffffu;
    if (obj) { phys_rw(obj + GAME_FPFOV, &gf, 4, 0); phys_rw(obj + GAME_FPFOV_VEH, &gv, 4, 0); }
    if (v) lg("First person FOV row: %s %u -> %u%% on top of the game setting (game FP FOV %d, vehicle %d)", what, v, 30 + 5 * v, (int)gf, (int)gv);
    else lg("First person FOV row: %s Off -> game setting only (game FP FOV %d, vehicle %d)", what, (int)gf, (int)gv);
}
static void fpfov_tick(void) {
    if (!g_game || !row_here(OWNTOG_TITLE_9, joaat_l("vip_fp_fov"))) { g_fpfov_last = -1; g_fp_pct = 100; return; }
    uint32_t v = 0;
    if (g_fpfov_last < 0) {                                   /* first sight this launch: the saved value into the row */
        v = fpfov_saved();
        if (phys_rw(g_base + OWNTOG_VAL_9, &v, 4, 1)) return;
        g_fpfov_last = (int)v; g_fp_pct = v ? (int)(30 + 5 * v) : 100;
        fpfov_log("restored", v);
        return;
    }
    if (phys_rw(g_base + OWNTOG_VAL_9, &v, 4, 0)) return;
    if (v > FPFOV_MAX) { v = FPFOV_MAX; phys_rw(g_base + OWNTOG_VAL_9, &v, 4, 1); }
    if ((int)v == g_fpfov_last) return;
    g_fpfov_last = (int)v; g_fp_pct = v ? (int)(30 + 5 * v) : 100;
    fpfov_save(v);
    check_row("First Person FOV", v ? "changed" : "off");
    fpfov_log("set", v);
    if (v) notify("First person FOV %u%%", 30 + 5 * v); else notify("First person FOV off (game setting)");
}
/* ---- Offline Store notice (gSN, asm/store_notice.asm): the text of the game's network box after a Store selection.
   /data/leonida-ee/store.txt, UTF-8, one line per line (made with the default below when missing). store_tick writes it to
   ST_TEXT as one string with the game's line break "~n~" before the group goes in, and again whenever the file
   changes. At most ST_LINES lines of ST_LINE bytes, which always fit ST_TMAX (8 x 120 + 7 "~n~" = 981 B); longer
   lines are cut and lines past the limit dropped, both logged. The title is the game's own "Store" label. */
#define ST_COUNT 0xE8031C8u
#define ST_TEXT  0xE803200u
#define ST_TMAX  0x400u
#define ST_LINES 8
#define ST_LINE  120
_Static_assert(ST_LINES * ST_LINE + (ST_LINES - 1) * 3 < ST_TMAX, "store text limits must fit ST_TMAX");
static const char ST_DEFAULT[] = ST_DEFAULT_TEXT;
static int64_t g_store_mtime = -1;
static uint32_t g_store_count;
static size_t utf8_cut(const char *s, size_t n) {      /* n, moved back so no UTF-8 sequence is split */
    while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    return n;
}
static size_t store_text_build(char *out) {
    static char raw[4096];
    size_t len = 0;
    FILE *f = fopen(ST_FILE, "r");
    if (!f && (f = fopen(ST_FILE, "w"))) { fputs(ST_DEFAULT, f); fclose(f); lg("Offline Store notice: wrote " ST_FILE); f = fopen(ST_FILE, "r"); }
    if (f) { len = fread(raw, 1, sizeof raw - 1, f); fclose(f); }
    if (!len) { len = sizeof ST_DEFAULT - 1; memcpy(raw, ST_DEFAULT, len); }
    raw[len] = 0;
    char *p = raw;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;   /* BOM */
    size_t o = 0, keep = 0; int lines = 0, cut = 0;     /* keep = length up to the last non-empty line */
    while (*p && lines < ST_LINES) {
        char *e = strchr(p, '\n'), *next = e ? e + 1 : p + strlen(p);
        size_t n = (size_t)((e ? e : next) - p);
        while (n && (p[n - 1] == '\r' || p[n - 1] == ' ' || p[n - 1] == '\t')) n--;
        if (n > ST_LINE) { n = utf8_cut(p, ST_LINE); cut++; }
        if (lines) { memcpy(out + o, "~n~", 3); o += 3; }
        memcpy(out + o, p, n); o += n; lines++;
        if (n) keep = o;
        p = next;
    }
    while (*p == '\r' || *p == '\n' || *p == ' ' || *p == '\t') p++;
    if (cut) lg("Offline Store notice: %d line(s) longer than %d bytes cut", cut, ST_LINE);
    if (*p) lg("Offline Store notice: only the first %d lines are shown, the rest of " ST_FILE " is left out", ST_LINES);
    out[keep] = 0;
    return keep;
}
static int store_text_write(void) {
    static char t[ST_TMAX], chk[ST_TMAX];
    size_t n = store_text_build(t);
    struct stat st;                                     /* noted on failure too: the next edit tries again, no log every second */
    g_store_mtime = stat(ST_FILE, &st) ? 0 : (int64_t)st.st_mtime;
    if (!n) { lg("Offline Store notice: " ST_FILE " has no text"); return -1; }
    if (phys_rw(g_base + ST_TEXT, t, n + 1, 1) || phys_rw(g_base + ST_TEXT, chk, n + 1, 0) || memcmp(t, chk, n + 1)) {
        lg("Offline Store notice: text write FAILED"); return -1;
    }
    lg("Offline Store notice: text %u bytes", (unsigned)n);
    return 0;
}
/* gSN's state for own_tick. The Store dot (gSN's only 1-byte line) may already be in place from a PS Patch System XML:
   the rest still original then counts as S_ORIG (apply_group writes the same byte again), not S_MIXED. */
static int sn_state(void) {
    int n = N_LINES(gSN), orig = 0, done = 0, dot_done = 0;
    for (int i = 0; i < n; i++) {
        int s = lines_state(&gSN[i], 1);
        if (s == S_FAIL) return S_FAIL;
        if (s == S_ORIG) orig++;
        else if (s == S_DONE) { done++; if (gSN[i].n == 1) dot_done = 1; }
    }
    if (done == n) return S_DONE;
    if (orig == n || (dot_done && done == 1 && orig == n - 1)) return S_ORIG;
    return S_MIXED;
}
static void store_tick(void) {                           /* once a second while the game runs */
    if (!g_game) { g_store_mtime = -1; g_store_count = 0; return; }
    if (!g_own || g_store_mtime < 0 || lines_state(gSN, N_LINES(gSN)) != S_DONE) return;
    struct stat st;
    int64_t mt = stat(ST_FILE, &st) ? 0 : (int64_t)st.st_mtime;
    if (mt != g_store_mtime) store_text_write();        /* edited (or removed: the default comes back) */
    uint32_t c;
    if (!phys_rw(g_base + ST_COUNT, &c, 4, 0) && c != g_store_count) { g_store_count = c; lg("Offline Store notice: shown (%u)", c); }
}
/* 120 Hz output without PS Patch System: the same method as PS Patch System (illusionyy, Apache-2.0,
   host/shellcode/user_videoout_120hz.cpp): sceVideoOutOpen is hooked, then IsOutputSupported / ConfigureOutput(handle, 15).
   The early screen-open method follows HSgod's research. */
static int g_hz_state; static int64_t g_hz_t0; static uint32_t g_hz_nre;
static const char *g_hz_off;   /* why 120 Hz cannot come on in this launch; NULL = it can (or not known yet) */
static const char HZ_LATE[] = "the payload started after GTA";   /* g_hz_off when the late load itself is the reason */
static char g_late_note[256];  /* patch_game: what a load after GTA's start costs this launch (one notification) */
static void late_note(const char *part) {
    size_t k = strlen(g_late_note);
    snprintf(g_late_note + k, sizeof g_late_note - k, "%s%s", k ? ", " : "", part);
}
#include "baggie.h"
#if BAGPIC
static void bagpic_tick(void);   /* bagpic.h, which needs the radio's functions for its picture */
#else
static void bagpic_tick(void) { }
#endif
#include "uncensored.h"
static int hz_wanted(void) { int gi = cfg_index("120 Hz"); return gi >= 0 && g_on[gi]; }
/* called right after the game appeared, with the game stopped (SIGSTOP); resumes it briefly while libs load */
static void hz_install(pid_t pid, uint64_t base) {
    uint32_t h = 0; intptr_t op = 0, isp = 0, cfg = 0; uint64_t slot = 0;
    for (int t = 0; t < 600; t++) {
        if (proc_cr3(pid) != g_cr3) return;
        if (!kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &h) && h) {
            op = kernel_dynlib_dlsym(pid, h, "sceVideoOutOpen");
            isp = kernel_dynlib_dlsym(pid, h, "sceVideoOutIsOutputSupported");
            cfg = kernel_dynlib_dlsym(pid, h, "sceVideoOutConfigureOutput");
            if (op && isp && cfg && !phys_rw(base + HZ_GOT, &slot, 8, 0) && slot) break;
        }
        kill(pid, SIGCONT); usleep(5000); kill(pid, SIGSTOP);
    }
    if (!op || !isp || !cfg || !slot) { lg("120 Hz: libSceVideoOut not ready (base %llx open %llx slot %llx)", (unsigned long long)base, (unsigned long long)op, (unsigned long long)slot); return; }
    g_base = base;
    uint64_t cave = base + HZ_CAVE;
    if (slot == cave) {
        if (lines_state(gHZ, N_LINES(gHZ)) != S_DONE) { g_hz_off = "different screen hook"; return; }
        uint32_t stat = 0;
        if (phys_rw(base + HZ_S + 24, &stat, 4, 0)) { lg("120 Hz: hook already in (result not readable)"); return; }
        if (stat > 1) g_hz_off = "the display does not take 120 Hz";
        else if (!stat && g_late) g_hz_off = "the game did not open its screen through the hook";
        lg("120 Hz: hook already in (result %u%s%s)", stat, g_hz_off ? ": not this launch, " : "", g_hz_off ? g_hz_off : "");
        return;
    }
    if (slot != (uint64_t)op) { lg("120 Hz: Open slot %llx is not libSceVideoOut %llx (other tool?): not touched", (unsigned long long)slot, (unsigned long long)op); return; }
    if (g_late) {   /* the game opened its screen long ago: a hook now would not switch it (console test 1, launch B) */
        g_hz_off = HZ_LATE;
        lg("120 Hz: not this launch: GTA had run %lld s when the payload started, so it had opened its screen"
           " already. 120 Hz comes on at the next GTA start with the payload running before it.", (long long)(gta_age_ms() / 1000));
        return;
    }
    uint64_t v[3] = { slot, (uint64_t)isp, (uint64_t)cfg }; uint32_t z[5] = {0}; uint64_t chk = 0;
    int st = lines_state(gHZ, N_LINES(gHZ));
    if (st != S_ORIG && st != S_DONE) {
        lg("120 Hz: cave area not free (state %d)", st);
        if (st == S_MIXED) taken_note("120 Hz");
        g_hz_off = st == S_MIXED ? "another mod's code is in its place" : "its place could not be read";
        return;
    }
    if (st == S_ORIG && !bss_free(HZ_S, 0x2C)) { g_hz_off = "its place in memory is not free"; return; }
    if ((st == S_ORIG && lines_write(gHZ, N_LINES(gHZ), 1)) || phys_rw(base + HZ_S, v, 24, 1) || phys_rw(base + HZ_S + 24, z, sizeof z, 1)) { lg("120 Hz: cave/bss write failed"); return; }
    if (phys_rw(base + HZ_GOT, &cave, 8, 1) || phys_rw(base + HZ_GOT, &chk, 8, 0) || chk != cave) { lg("120 Hz: GOT write failed"); return; }
    if (g_found_running)   /* loaded in the first seconds of a launch: the hook's own report says whether it was in time */
        lg("120 Hz: Open hooked %lld ms after GTA started: 120 Hz comes on if the game had not opened its screen yet (the"
           " log says which within a minute) (open %llx isp %llx cfg %llx)", (long long)gta_age_ms(), (unsigned long long)op, (unsigned long long)isp, (unsigned long long)cfg);
    else lg("120 Hz: Open hooked at game start, before the game opened VideoOut (open %llx isp %llx cfg %llx)", (unsigned long long)op, (unsigned long long)isp, (unsigned long long)cfg);
}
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
/* Freecam (asm/freecam.asm, R3 + D-pad Left): the cave keeps its state at FC_S (bss tail). Once per game start the
   payload gives it the speed / look values of freecam.txt; when D-pad Up / Down change the speed in game it is saved
   back. On / off is shown as a notification, and the hook counters go to the log (H_CAM has to count every frame). */
#define FCCFG    DIR_ "/freecam.txt"
struct fcst { uint32_t on, prev, npad, ncam, ncamon, supp; float yaw, pitch, pos[4], right[4], fwd[4], up[4], speed, look; uint32_t ntog; };
static int g_fc_init; static uint32_t g_fc_tog; static float g_fc_speed, g_fc_look;
static void fc_save(float speed, float look) {
    FILE *f = fopen(FCCFG, "w");
    if (!f) return;
    fprintf(f, "# Leonida Enhanced Freecam (R3 + D-pad Left). Left stick move, right stick look, R1 / L1 up / down,\n"
               "# R2 faster (x5), L2 slower (x0.1), D-pad Up / Down double / halve the speed (saved here).\n"
               "# speed = metres per second (0.25 to 128), look = turn speed in radians per second.\n"
               "speed=%g\nlook=%g\n", (double)speed, (double)look);
    fclose(f);
}
static void fc_read(float *speed, float *look) {
    *speed = 5.0f; *look = 2.0f;
    FILE *f = fopen(FCCFG, "r");
    if (!f) { fc_save(*speed, *look); return; }
    char b[128];
    while (fgets(b, sizeof b, f)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        if (*k == '#' || !strchr(k, '=')) continue;
        float v = (float)atof(strchr(k, '=') + 1);
        if (keyis(k, "speed") && v > 0) *speed = v < 0.25f ? 0.25f : v > 128.0f ? 128.0f : v;
        if (keyis(k, "look") && v > 0) *look = v > 20.0f ? 20.0f : v;
    }
    fclose(f);
}
static void fc_tick(void) {
    const struct pgroup *g = NULL;
    for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (GROUPS[i].l == gFC) g = &GROUPS[i];
    if (!g || group_state(g_base, g) != S_DONE) return;
    struct fcst s;
    if (phys_rw(g_base + FC_S, &s, sizeof s, 0)) return;
    check_ran("Freecam", s.npad);
    if (!g_fc_init) {
        fc_read(&g_fc_speed, &g_fc_look);
        phys_rw(g_base + FC_S + offsetof(struct fcst, speed), &g_fc_speed, 4, 1);
        phys_rw(g_base + FC_S + offsetof(struct fcst, look), &g_fc_look, 4, 1);
        g_fc_init = 1; g_fc_tog = s.ntog;
        lg("Freecam: speed %g m/s, look %g rad/s", (double)g_fc_speed, (double)g_fc_look);
        return;
    }
    static int every; static uint32_t last_pad = 0xffffffffu, last_cam;
    if (++every >= 10 && (s.npad != last_pad || s.ncam != last_cam)) {   /* both hooks must count every frame */
        lg("Freecam hooks: pad %u (+%u), camera %u (+%u) in ~10 s, held %08x, %s", s.npad, s.npad - last_pad,
           s.ncam, s.ncam - last_cam, s.prev, s.on ? "on" : "off");
        every = 0; last_pad = s.npad; last_cam = s.ncam;
    }
    if (s.ntog != g_fc_tog) {
        g_fc_tog = s.ntog;
        if (s.on) notify("Freecam on\nL stick move, R stick look\nR1 / L1 up / down, R2 fast, L2 slow\n"
                         "D-pad Up / Down: double / halve speed (%g m/s)\nR3 + Left: back", (double)s.speed);
        else notify("Freecam off");
        lg("Freecam %s: hooks pad %u, camera %u (%u while on)", s.on ? "on" : "off", s.npad, s.ncam, s.ncamon);
    }
    if (s.speed > 0 && s.speed != g_fc_speed) {
        g_fc_speed = s.speed; fc_save(g_fc_speed, g_fc_look);
        lg("Freecam: speed %g m/s (saved)", (double)g_fc_speed);
    }
}
#define GY_S     0xE800900u     /* own memory block (OWN_RVA) */
#define GYCFG    DIR_ "/gyro.txt"
#define GYROWS   DIR_ "/gyrorows.txt"
/* Gyro aim v7 (GYRO-AIM.md): the cave turns the active game camera directly (method: Gyro4All by gfgerard, MIT).
   Settings in gyro/gyro.c struct S: +0x20 mode, sens_yaw, sens_pitch, dz, smooth,
   +0x4C local (0 = player space), +0xBC tpoff, fpoff. Checked every second.
   LEONIDA > Camera rows: Gyro Aim (on/off = the "Gyro aim" group, tog_tick), Third Person, First Person,
   Sensitivity X (yaw, row 14) and Sensitivity Y (pitch, row 18), 1-30, 10 = 1.0 (saved in gyrorows.txt; PR #151 by
   FranLMSP, rows placed for 2.0). gyro.txt = invert_x / invert_y and the advanced values. */
struct gyset { uint32_t mode; float sens_yaw, sens_pitch, dz, smooth; };
static int g_gy_init;
static float g_gy_sens = 1.0f, g_gy_pitch = 1.0f, g_gy_dz = 0.01f, g_gy_sm = 0.0f;
static int g_gy_mode = 1, g_gy_ix, g_gy_iy;
static uint32_t g_gyr[6] = { 1, 1, 10, 10, 0, 0 }; /* rows: third / first person, sensitivity X, Y (PR #151), invert X, Y */
static int g_gyr_last = -1;
static void gy_write_default(void) {
    FILE *f = fopen(GYCFG, "w"); if (!f) return;
    fprintf(f, "# Leonida Enhanced Gyro aim: LEONIDA tab > Camera > Gyro Aim (hold L2 on foot and turn the controller to aim).\n"
               "# The Camera rows (third / first person, sensitivity X / Y, invert X / Y) are used when they are there; these are the rest.\n"
               "# sensitivity = camera degrees per controller degree (only without the Sensitivity X / Y rows), 0.1 to 10.\n"
               "# pitch = extra factor for up/down on top of the Y row (1 = same as left/right).\n"
               "# invert_x = 1: left/right the other way. invert_y = 1: up/down the other way (only until the Invert rows are switched).\n"
               "# deadzone = rad/s ignored (stops drift, 0.01). smoothing = rad/s below which small shakes are averaged (0 = off, try 0.05).\n"
               "# mode = 1 while aiming with L2, 2 always on foot.\n"
               "sensitivity=1.0\npitch=1.0\ninvert_x=0\ninvert_y=0\ndeadzone=0.01\nsmoothing=0\nmode=1\n");
    fclose(f);
}
static void gy_read(void) {
    float sens = 1.0f, sp = 1.0f, dz = 0.01f, sm = 0.0f; int inv_x = 0, inv_y = 0, mode = 1, v3 = 0;
    FILE *f = fopen(GYCFG, "r");
    if (!f) gy_write_default();
    else {
        char b[160];
        while (fgets(b, sizeof b, f)) {
            if (strstr(b, "roll=") || strstr(b, "accel=")) v3 = 1;   /* stick-route test build file */
            char *k = b; while (*k == ' ' || *k == '\t') k++;
            if (*k == '#' || !strchr(k, '=')) continue;
            float v = (float)atof(strchr(k, '=') + 1);
            if (keyis(k, "sensitivity") && v > 0) sens = v < 0.1f ? 0.1f : v > 10.0f ? 10.0f : v;
            if (keyis(k, "pitch") && v > 0) sp = v > 10.0f ? 10.0f : v;
            if (keyis(k, "invert_x")) inv_x = v != 0;
            if (keyis(k, "invert_y")) inv_y = v != 0;
            if (keyis(k, "deadzone") && v >= 0) dz = v > 0.5f ? 0.5f : v;
            if (keyis(k, "smoothing") && v >= 0) sm = v > 1.0f ? 1.0f : v;
            if (keyis(k, "mode") && (v == 1 || v == 2)) mode = (int)v;
        }
        fclose(f);
        if (v3) { lg("Gyro aim: gyro.txt from a test build, written again with the defaults"); gy_write_default();
                  sens = 1.0f; sp = 1.0f; inv_x = inv_y = 0; dz = 0.01f; sm = 0.0f; mode = 1; }
    }
    g_gy_sens = sens; g_gy_pitch = sp; g_gy_dz = dz; g_gy_sm = sm; g_gy_mode = mode; g_gy_ix = inv_x; g_gy_iy = inv_y;
}
/* gyrorows.txt: tp fp sensX sensY invX invY. Older files: 3 values (one sensitivity for both axes) or 4 (no invert):
   the invert rows then start from gyro.txt invert_x / invert_y. */
static void gyrows_load(void) {
    FILE *f = fopen(GYROWS, "r"); unsigned a[6];
    if (!g_gy_init) { gy_read(); g_gy_init = 1; }
    g_gyr[4] = g_gy_ix != 0; g_gyr[5] = g_gy_iy != 0;
    if (f) {
        int n = fscanf(f, "%u %u %u %u %u %u", &a[0], &a[1], &a[2], &a[3], &a[4], &a[5]);
        if (n == 3 && a[2] >= 1 && a[2] <= 30) a[3] = a[2];
        if (n < 6) { a[4] = g_gyr[4]; a[5] = g_gyr[5]; }
        if (n >= 3 && a[2] >= 1 && a[2] <= 30 && a[3] >= 1 && a[3] <= 30)
            for (int i = 0; i < 6; i++) g_gyr[i] = (i == 2 || i == 3) ? a[i] : a[i] != 0;
        fclose(f);
    }
}
static void gyrows_save(void) {
    FILE *f = fopen(GYROWS, "w");
    if (f) { fprintf(f, "%u %u %u %u %u %u\n", g_gyr[0], g_gyr[1], g_gyr[2], g_gyr[3], g_gyr[4], g_gyr[5]); fclose(f); }
}
#define GYR_N 6
#define GYR_SLIDER(i) ((i) == 2 || (i) == 3)
static const uint32_t GYR_TITLE[GYR_N] = { OWNTOG_TITLE_12, OWNTOG_TITLE_13, OWNTOG_TITLE_14, OWNTOG_TITLE_18, OWNTOG_TITLE_19, OWNTOG_TITLE_20 };
static const uint32_t GYR_VAL[GYR_N] = { OWNTOG_VAL_12, OWNTOG_VAL_13, OWNTOG_VAL_14, OWNTOG_VAL_18, OWNTOG_VAL_19, OWNTOG_VAL_20 };
static const char *const GYR_KEY[GYR_N] = { "vip_gyro_tp", "vip_gyro_fp", "vip_gyro_sens", "vip_gyro_sens_y", "vip_gyro_inv_x", "vip_gyro_inv_y" };
static const char *const GYR_NAME[GYR_N] = { "Gyro third person", "Gyro first person", "Gyro sensitivity X", "Gyro sensitivity Y",
                                             "Gyro invert X", "Gyro invert Y" };
/* the 6 setting rows: first sight this launch = saved values into the rows, then follow them. 1 = rows in use */
static int gyrows_tick(void) {
    for (int i = 0; i < GYR_N; i++) if (!row_here(GYR_TITLE[i], joaat_l(GYR_KEY[i]))) { g_gyr_last = -1; return 0; }
    if (g_gyr_last < 0) {
        gyrows_load();
        for (int i = 0; i < GYR_N; i++) {
            if (GYR_SLIDER(i)) phys_rw(g_base + GYR_VAL[i], &g_gyr[i], 4, 1);
            else { uint8_t b = (uint8_t)g_gyr[i]; phys_rw(g_base + GYR_VAL[i], &b, 1, 1); }
        }
        g_gyr_last = 1;
        lg("Gyro aim rows: restored third person %u, first person %u, sensitivity X %u, Y %u, invert X %u, Y %u",
           g_gyr[0], g_gyr[1], g_gyr[2], g_gyr[3], g_gyr[4], g_gyr[5]);
        return 1;
    }
    int changed = -1;
    for (int i = 0; i < GYR_N; i++) {
        uint32_t v = 0;
        if (GYR_SLIDER(i)) {
            if (phys_rw(g_base + GYR_VAL[i], &v, 4, 0)) return 1;
            if (v == 0) { g_gyr_last = -1; return 1; }   /* the menu never gives 0: an empty row (new game) = restore, never save */
            if (v > 30) { v = 30; phys_rw(g_base + GYR_VAL[i], &v, 4, 1); }
        } else { uint8_t b = 0; if (phys_rw(g_base + GYR_VAL[i], &b, 1, 0)) return 1; v = b != 0; }
        if (v != g_gyr[i]) { g_gyr[i] = v; changed = i; }
    }
    if (changed >= 0) {
        gyrows_save();
        if (GYR_SLIDER(changed)) notify("Gyro sensitivity %c %u.%u", changed == 2 ? 'X' : 'Y', g_gyr[changed] / 10, g_gyr[changed] % 10);
        else notify("%s %s", GYR_NAME[changed], g_gyr[changed] ? "on" : "off");
        lg("Gyro aim rows: %s -> %u", GYR_NAME[changed], g_gyr[changed]);
    }
    return 1;
}
static void gy_tick(void) {
    if (!g_own) return;
    int rows = g_tab_ready && gyrows_tick();
    if (lines_state(gGY + 1, N_LINES(gGY) - 1) != S_DONE) return;
    /* A first menu activation needs the constants too. Never overwrite a foreign or unreadable block. */
    int constants = lines_state(gGY, 1);
    if (constants != S_DONE) {
        if (constants != S_ORIG || lines_write(gGY, 1, 1)) return;
        lg("Gyro aim: constants restored");
    }
    if (!g_gy_init) { gy_read(); g_gy_init = 1; }
    float syaw = rows ? (float)g_gyr[2] * 0.1f : g_gy_sens;      /* X row (yaw) */
    float spitch = (rows ? (float)g_gyr[3] * 0.1f : g_gy_sens) * g_gy_pitch;   /* Y row (pitch) x gyro.txt pitch */
    int ix = rows ? (int)g_gyr[4] : g_gy_ix, iy = rows ? (int)g_gyr[5] : g_gy_iy;   /* invert: the rows (start from gyro.txt) */
    struct gyset w = { (uint32_t)g_gy_mode, ix ? -syaw : syaw, iy ? -spitch : spitch, g_gy_dz, g_gy_sm };
    uint32_t local = 0, off[2] = { rows ? !g_gyr[0] : 0u, rows ? !g_gyr[1] : 0u };
    struct gyset cur; uint32_t coff[2];
    if (phys_rw(g_base + GY_S + 0x20, &cur, sizeof cur, 0) || phys_rw(g_base + GY_S + 0xBC, coff, 8, 0)) return;
    if (memcmp(&cur, &w, sizeof w) || memcmp(coff, off, 8)) {   /* first time, a row change, or the game cleared it */
        phys_rw(g_base + GY_S + 0x20, &w, sizeof w, 1);
        phys_rw(g_base + GY_S + 0x4C, &local, 4, 1);
        phys_rw(g_base + GY_S + 0xBC, off, 8, 1);
        lg("Gyro aim: mode %u, sensitivity %.2f / %.2f, deadzone %.3f, smoothing %.3f, third person %s, first person %s",
           w.mode, (double)w.sens_yaw, (double)w.sens_pitch, (double)w.dz, (double)w.smooth,
           off[0] ? "off" : "on", off[1] ? "off" : "on");
    }
    static int every; static uint32_t last_f = 0xffffffffu, last_a; uint32_t fa[2];
    if (++every >= 30 && !phys_rw(g_base + GY_S + 0x34, fa, 8, 0)) {
        if (fa[0] != last_f) lg("Gyro aim: pad frames %u (+%u), aiming frames %u (+%u)", fa[0], fa[0] - last_f, fa[1], fa[1] - last_a);
        every = 0; last_f = fa[0]; last_a = fa[1];
    }
}
#if HAS_RADIO
#include "radio_runtime.h"
#if BAGPIC
#include "bagpic_rgba.h"   /* bagpic/baggie.rgba, drawn by bagpic/mk_picture.py */
#include "bagpic.h"
#endif
#endif
/* Color filter (PR #105, SoftCastleCode): rows 15 / 16 of the LEONIDA tab (runs/owntab TOG_ROWS) */
#define CFROW_TITLE_0 OWNTOG_TITLE_15
#define CFROW_VAL_0   OWNTOG_VAL_15
#define CFROW_TITLE_1 OWNTOG_TITLE_16
#define CFROW_VAL_1   OWNTOG_VAL_16
/* Color filter presets: row value = index, 0 = Off. hash = joaat of the game's timecycle modifier name */
/* own presets (CF_VARS, colorfilter.h): {var, value, value B} lists put on the host modifier */
#define CF_NV(a) (uint8_t)(sizeof a / sizeof a[0])
static const struct cf_prm CF_V_MEXICO[] = { {CF_TINT_R, 1.0f, 0}, {CF_TINT_G, 0.6f, 0}, {CF_TINT_B, 0.2f, 0}, {CF_SATURATION, 0.8f, 0} };
static const struct cf_prm CF_V_BLEACH[] = { {CF_PHOTO_GRADE, 1.0f, 1.0f}, {CF_PHOTO_SATURATION, 0.4f, 0}, {CF_PHOTO_CONTRAST, 1.4f, 0} };
static const struct cf_prm CF_V_COLD[] = { {CF_TINT_R, 0.5f, 0}, {CF_TINT_G, 0.75f, 0}, {CF_TINT_B, 1.0f, 0}, {CF_SATURATION, 0.8f, 0} };
static const struct cf_prm CF_V_MATRIX[] = { {CF_TINT_R, 0.6f, 0}, {CF_TINT_G, 1.0f, 0}, {CF_TINT_B, 0.6f, 0}, {CF_PHOTO_GRADE, 1.0f, 1.0f}, {CF_PHOTO_CONTRAST, 1.2f, 0} };
static const struct cf_preset CF_PRESETS[] = {
  { "Off", CF_GAME, 0, 0, NULL, 0 },
  { "Vice Neon", CF_GAME, 0x31ff0742u, 10, NULL, 0 },
  { "Miami Pink", CF_GAME, 0x1ed22753u, 8, NULL, 0 },
  { "Mexico Filter", CF_VARS, 0, 10, CF_V_MEXICO, CF_NV(CF_V_MEXICO) },
  { "Golden Hour", CF_GAME, 0xbe2a1262u, 10, NULL, 0 },
  { "Synthwave", CF_GAME, 0x4c573bf2u, 10, NULL, 0 },
  { "Noir", CF_GAME, 0x4d59e4ecu, 10, NULL, 0 },
  { "Old Film", CF_GAME, 0x01057e68u, 10, NULL, 0 },
  { "Night Vision", CF_GAME, 0xcbb5568au, 10, NULL, 0 },
  { "Bleach", CF_VARS, 0, 10, CF_V_BLEACH, CF_NV(CF_V_BLEACH) },
  { "Cold Blue", CF_VARS, 0, 10, CF_V_COLD, CF_NV(CF_V_COLD) },
  { "Matrix", CF_VARS, 0, 10, CF_V_MATRIX, CF_NV(CF_V_MATRIX) },
};
#define CF_N (int)(sizeof CF_PRESETS / sizeof CF_PRESETS[0])
/* ---- Color filter rows (LEONIDA tab, payload only): one of the game's own timecycle modifiers as a live color look,
   through the per-frame override slot. Steps aside while the game holds the slot (colorfilter.h). */
#define CFCFG DIR_ "/colorfilter.txt"
static struct cf_state g_cf; static struct cf_ui g_cfu; static int32_t g_cf_idx[CF_N];
static int g_cf_ready, g_cf_n_last, g_cf_err, g_cf_tries, g_cf_miss; static int64_t g_cf_try, g_cf_note_at;
static int32_t g_cf_host; static uint64_t g_cf_hobj; static int g_cf_loaded;   /* own presets: host modifier, preset on it */
static int cf_prd(void *c, uint64_t va, void *b, size_t n) { (void)c; return phys_rw(va, b, n, 0); }
static int cf_pwr(void *c, uint64_t va, const void *b, size_t n) { (void)c; return phys_rw(va, (void *)b, n, 1); }
/* Issue #206: in cutscenes the game turns the override slot on at 1.0 without touching the index and off
   again at scene changes: our preset flashed at full strength, then went missing, until the
   next cf_tick (console, 2026-12-09: 2-5 frames each). gCFS (asm/cf_apply_own.asm) makes the game's own per-frame slot
   check apply CF_OWN_IDX at CF_OWN_STR while the slot is off or holds our index, so the game cannot change our preset
   between two ticks. Own block only: without it the filter works as before. */
#define CF_OWN_IDX 0xE8011F0u   /* i32: our preset's index while we apply it, else -1 */
#define CF_OWN_STR 0xE8011F4u   /* f32 */
static int g_cf_hook; static int32_t g_cf_oidx; static float g_cf_ostr;   /* hook: 0 not yet, 1 in, -1 not as expected */
static void cf_own_sync(int32_t idx, float s) {
    if (!g_own || g_cf_hook < 0 || g_only_tab) return;                  /* a safe start: a filter picked in it runs without the hook */
    if (!g_cf_hook || idx != g_cf_oidx || s != g_cf_ostr) {             /* strength first, then the index */
        if (phys_rw(g_base + CF_OWN_STR, &s, 4, 1) || phys_rw(g_base + CF_OWN_IDX, &idx, 4, 1)) return;
        g_cf_oidx = idx; g_cf_ostr = s;
    }
    if (g_cf_hook) return;
    int st = lines_state(gCFS, N_LINES(gCFS));                                     /* S_DONE: left in by an earlier payload run */
    g_cf_hook = st == S_DONE || (st == S_ORIG && !live_write(gCFS, N_LINES(gCFS), 1)) ? 1 : -1;   /* the site with the game stopped */
    lg("Color filter: apply hook %s", g_cf_hook > 0 ? "in" : "FAILED (bytes not as expected): slot only, as before");
}
static void cf_reset(void) {
    g_cf = (struct cf_state){ CF_OFF, -1, -1 }; memset(&g_cfu, 0, sizeof g_cfu);
    g_cf_ready = 0; g_cf_n_last = -1; g_cf_err = 0; g_cf_try = 0;
    g_cf_tries = 0; g_cf_miss = 0; g_cf_note_at = 0;
    g_cf_host = -1; g_cf_hobj = 0; g_cf_loaded = -1;
    g_cf_hook = 0; g_cf_oidx = -1; g_cf_ostr = 0.0f;
}
/* game and own presets: own ones need the host modifier (colorfilter.h) and the own memory block for its params */
static int cf_resolve_all(const struct cf_mem *m) {
    if (!g_own || cf_host_find(m, &g_cf_host, &g_cf_hobj)) g_cf_host = -1;
    g_cf_loaded = -1;
    return cf_resolve(m, CF_PRESETS, CF_N, g_cf_idx, g_cf_host);
}
static void cf_cfg_load(uint32_t *p, uint32_t *s) {
    char b[512]; size_t n = 0; FILE *f = fopen(CFCFG, "r");
    if (f) { n = fread(b, 1, sizeof b - 1, f); fclose(f); }
    b[n] = 0;
    if (cf_cfg_parse(b, p, s)) { *p = 0; *s = 0; }
    if (*p >= (uint32_t)CF_N) *p = 0;
    if (*s > 10) *s = 10;
    if (g_only_tab) *p = 0;
}
static void cf_cfg_save(uint32_t p, uint32_t s) {
    char b[256]; FILE *f = fopen(CFCFG, "w");
    if (!f) { lg("Color filter: cannot write " CFCFG); return; }
    cf_cfg_format(b, sizeof b, p, s); fputs(b, f); fclose(f);
}
static void cf_tick(void) {
    if (!g_game) return;
    struct cf_mem m = { cf_prd, cf_pwr, NULL, g_base };
    int rows = row_here(CFROW_TITLE_0, joaat_l("vip_color_filter")) && row_here(CFROW_TITLE_1, joaat_l("vip_filter_strength"));
    g_cf_miss = rows ? 0 : g_cf_miss + 1;
    if (g_cf_miss >= 3) { check_none("Color filter"); cf_step(&m, &g_cf, -1, 0.0f); if (g_cf_hook > 0) cf_own_sync(-1, 0.0f); return; }
    if (!rows) return;                       /* a missed read: keep the filter as it is */
    int64_t t = now_ms();
    if (t >= g_cf_try) {                     /* once a second: modifier table stable for 1 s, then the presets */
        g_cf_try = t + 1000;
        int n = cf_mods_count(&m);
        if (!g_cf_ready) {
            if (g_own_pending) return;                       /* own presets need the own memory block: made first */
            g_cf_tries++;
            if (n <= 0 || n != g_cf_n_last) {
                g_cf_n_last = n;
                if (g_cf_tries == 60) { lg("Color filter: modifier table not ready after 60 s"); notify("Color filter not ready"); }
                return;
            }
            int ok = cf_resolve_all(&m);
            if (ok < CF_N - 1 && g_cf_tries < 30) return;       /* table may still be filling: try again */
            lg("Color filter: %d modifiers, %d of %d presets found, host modifier %d", n, ok, CF_N - 1, g_cf_host);
            for (int i = 1; i < CF_N; i++) if (g_cf_idx[i] < 0) {
                if (CF_PRESETS[i].kind == CF_VARS) lg("  preset '%s' not available: %s", CF_PRESETS[i].name, g_own ? "no empty modifier to put it on" : "the own memory block is not in the game");
                else lg("  preset '%s' (%08x) not found", CF_PRESETS[i].name, CF_PRESETS[i].hash);
            }
            uint32_t p, s; cf_cfg_load(&p, &s);  /* the game does not keep our rows: put the player's choice back */
            phys_rw(g_base + CFROW_VAL_0, &p, 4, 1); phys_rw(g_base + CFROW_VAL_1, &s, 4, 1);
            lg("Color filter: restored preset %u strength %u", p, s);
            int32_t prior = -1;
            if (p && g_cf_idx[p] >= 0 && lines_state(gCFS, N_LINES(gCFS)) == S_DONE &&
                !phys_rw(g_base + CF_OWN_IDX, &prior, sizeof prior, 0) && prior == g_cf_idx[p] &&
                cf_adopt(&m, &g_cf, prior)) lg("Color filter: took back the filter left in the slot (modifier %d)", g_cf.idx);
            g_cf_ready = 1;
        } else if (n > 0 && n != g_cf_n_last) {             /* table rebuilt (e.g. a load): indices may have moved */
            g_cf_n_last = n;
            int ok = cf_resolve_all(&m);
            lg("Color filter: modifier table changed (%d), %d of %d presets found", n, ok, CF_N - 1);
        }
    }
    if (!g_cf_ready) return;
    uint32_t p = 0, s = 0;
    if (phys_rw(g_base + CFROW_VAL_0, &p, 4, 0) || phys_rw(g_base + CFROW_VAL_1, &s, 4, 0)) return;
    uint32_t p0 = p, s0 = s;
    int f = cf_ui_update(&g_cfu, &p, &s, t, CF_N);
    if (p != p0) phys_rw(g_base + CFROW_VAL_0, &p, 4, 1);
    if (s != s0) phys_rw(g_base + CFROW_VAL_1, &s, 4, 1);
    if (f & (CF_UI_PRESET | CF_UI_STRENGTH)) {
        g_cf_note_at = t + 500;              /* one notification once the row stops moving */
        check_row("Color filter", CF_PRESETS[p].name);
        lg("Color filter row: preset %u (%s) strength %u", p, CF_PRESETS[p].name, s);
    }
    if (g_cf_note_at && t >= g_cf_note_at) {
        g_cf_note_at = 0;
        if (!p) notify("Color filter: Off");
        else if (g_cf_idx[p] < 0) notify("Color filter: %s not available", CF_PRESETS[p].name);
        else notify("Color filter: %s %u%%", CF_PRESETS[p].name, cf_strength(CF_PRESETS, CF_N, p, s) * 10);
    }
    if (f & CF_UI_SAVE) cf_cfg_save(p, s);
    if (p && CF_PRESETS[p].kind == CF_VARS && g_cf_idx[p] >= 0 && g_cf_loaded != (int)p) {
        if (cf_host_set(&m, g_cf_host, g_cf_hobj, CF_PRESETS[p].vars, CF_PRESETS[p].nvars)) { lg("Color filter: host not writable"); return; }
        g_cf_loaded = (int)p;
    }
    float want_s = (float)cf_strength(CF_PRESETS, CF_N, p, s) / 10.0f;
    int ev = cf_step(&m, &g_cf, p ? g_cf_idx[p] : -1, want_s);
    cf_own_sync(g_cf.mode == CF_APPLYING ? g_cf.idx : -1, want_s);
    check_value("Color filter", !p || g_cf.mode == CF_APPLYING ? CHECK_OK : g_cf.mode == CF_YIELDED ? CHECK_WAITS : CHECK_WRONG, "%s, %s", CF_PRESETS[p].name,
                !p ? "off" : g_cf_idx[p] < 0 ? "not available in this game" : g_cf.mode == CF_APPLYING ? "in" :
                g_cf.mode == CF_YIELDED ? "the game uses the filter slot itself now" : "not in");
    if (ev == CF_EV_YIELD) lg("Color filter: the game uses the slot (modifier %d), stepping aside", g_cf.game_idx);
    else if (ev == CF_EV_RESUME) lg("Color filter: slot free again, filter back on");
    else if (ev == CF_EV_ERR) { if (!g_cf_err) lg("Color filter: override slot not readable / writable"); g_cf_err = 1; }
    else g_cf_err = 0;
}
#if HAS_WORLD
#include "world.h"
#endif
/* Smooth steering: the stick store site must hold the original bytes or ours; anything else (another mod's hook) is
   left alone, as for other groups. */
static int ss_apply(void) {
    uint8_t j[5], o[5], c[5];
    if (lines_write(&gSS[0], 1, 1)) { lg("Smooth steering: cave write at rva %x FAILED", gSS[0].rva); return -1; }
    hexb(gSS[1].new_, j, 5); hexb(gSS[1].orig, o, 5);
    if (own_site_write(g_pid, g_base + gSS[1].rva, j, 5) || phys_rw(g_base + gSS[1].rva, c, 5, 0) || memcmp(c, j, 5)) {
        if (g_own_gone) { lg("Smooth steering: the game closed during the hook write"); return -1; }
        int back = !own_site_write(g_pid, g_base + gSS[1].rva, o, 5);
        lg("Smooth steering: hook write at rva %x FAILED (earlier bytes %s)", gSS[1].rva, back ? "put back" : "NOT put back");
        return -1;
    }
    return 0;
}
#if HAS_CASH
#include "cash.h"   /* ATM cash steps: ca_on (own_tick, atm_set), ca_off (atm_set), ca_tick / ca_fast (game_loop) */
#endif
/* ------------------------------------------------------------ the 2.0.0 option rows (src/port/tabrows.py)
   Every option has a row in the LEONIDA tab, so nobody needs settings.txt. A start row shows and sets what settings.txt
   holds for the next game start (g_cfg); this game's g_on stays as it was applied. A live row shows what is in the game
   now and switches it at once, then keeps settings.txt in step; when the game's state changes otherwise the row
   follows it. notes/ee200-tabrows.md lists which options are live and why the others wait for the next start. */

static const struct pgroup *group_named(const char *name) { int i = cfg_index(name); return i < 0 ? NULL : &GROUPS[i]; }
static int live_get(const char *name) {
    const struct pgroup *g = group_named(name);
    return g && g->n && supported_setting(g) ? live_state(g->l, g->n) : -1;
}
static int live_set(const char *name, int on) {
    const struct pgroup *g = group_named(name);
    if (!g || !g->n || (in_own(g) && !g_own) || live_get(name) < 0) return -1;
    return live_write(g->l, g->n, on);
}
static int rpv_get(void) { return live_get("Remote Play vibration fix"); }
static int rpv_set(int v) { return live_set("Remote Play vibration fix", v); }
static int rec_get(void) { return live_get("Allow recording everywhere"); }
static int rec_set(int v) { return live_set("Allow recording everywhere", v); }
static int ss_get(void) { return g_own ? live_get("Smooth steering") : -1; }
static int ss_set(int v) { return live_set("Smooth steering", v); }
/* The camera's state in the bss tail, before its code goes in for the first time in this game: free, or not ours to use */
static int fc_place_ok(void) {
    return !HAS_DATA_LOOK || lines_state(&gFC[0], 1) != S_ORIG || (bss_free(FC_S, 0x40) && bss_free(FC_S + 0x40, 0x40));
}
static int fcr_get(void) { return live_get("Freecam"); }
static int fcr_set(int v) {
    uint32_t on = 0;
    if (!v && !phys_rw(g_base + FC_S + offsetof(struct fcst, on), &on, 4, 0) && on) {
        lg("Freecam row: off refused, the free camera is in use");
        notify("Freecam is in use: R3 + D-pad Left first, then switch it off");
        return -2;                                         /* told the player already */
    }
    int r = v && !fc_place_ok() ? -1 : live_set("Freecam", v);
    if (!r) g_fc_init = 0;                                 /* fc_tick sets speed and look again when it is back */
    return r;
}
static int sn_get(void) {                              /* S_MIXED with only our caves left in: switched off by the row */
    if (!g_own) return -1;
    int s = sn_state();
    return s == S_DONE ? 1 : s == S_ORIG || live_state(gSN, N_LINES(gSN)) == 0 ? 0 : -1;
}
static int sn_set(int v) {
    if (sn_get() < 0 || (v && store_text_write())) return -1;
    int r = live_write(gSN, N_LINES(gSN), v);
    if (!r && v) phys_rw(g_base + ST_COUNT, &g_store_count, 4, 0);
    return r;
}
#if HAS_CASH
static int atm_get(void) { return g_own ? g_ca.on && !g_ca.hq : -1; }
static int atm_set(int v) {
    if (!g_own) return -1;
    if (!v) { ca_off(); return 0; }
    int r = ca_on();
    uint64_t slot = 0;
    if (r == 2) { lg("ATM cash steps row: HQ Cash Control has the pad hook in this game: left to it"); return -1; }
    if (r < 0) return -1;
    if (ca_rd(g_base + CA_GOT, &slot, 8) || slot != g_base + CA_CAVE) {   /* another mod's hook stayed in the slot (r 1) */
        lg("ATM cash steps row: the pad read slot holds another mod's hook (%llx): not switched on", (unsigned long long)slot);
        ca_off();
        return -1;
    }
    return 0;
}
#endif
static int kpr_get(void) { return g_own ? live_get("Cash keypad") : -1; }
static int kpr_set(int v) { return live_set("Cash keypad", v); }
static int gdr_get(void) { return live_get("Gore dead bodies"); }
static int gdr_set(int v) { return live_set("Gore dead bodies", v); }
static int exr_get(void) { return live_get("Explosion dismemberment"); }
static int exr_set(int v) { return live_set("Explosion dismemberment", v); }
#if HAS_CLOTHES
#include "clothes.h"
#endif
/* Menu Music row: 0 the game's, 1 off (gMM), 2 the radio plays on (gMM and the hooks gMR) */
#define MR_S 0xE824200u                                /* asm/menu_radio.asm: u8 HEARD, MENU, SWEEP, PLAY, WAIT, 3 pointers KEEP */
static int mm_get(void) {
    int off = live_get("Menu music off"), radio = live_get("Menu music radio");
    return off < 0 || radio < 0 || (radio && !off) ? -1 : off + radio;
}
static int mm_set(int v) {
    static const uint8_t none[0x20];
    if (mm_get() < 0) return -1;
    if (v < 2) {
        /* the sound update's hook (the last line) goes a moment later: with PLAY at 0 it gives the station sound it kept
           in an open menu its Pause, which the game itself would not do any more. SWEEP to 0: nothing counts it down now */
        if (live_get("Menu music radio")) {
            if (live_write(gMR, N_LINES(gMR) - 1, 0) || phys_rw(g_base + MR_S + 2, (void *)none, 2, 1)) return -1;   /* SWEEP, PLAY */
            usleep(200000);
        }
        return live_write(gMR, N_LINES(gMR), 0) || live_set("Menu music off", v) ? -1 : 0;
    }
    /* Off first: never the radio over the menu's own music, and a payload stopped in between leaves a plain Off */
    if (live_set("Menu music off", 1) || phys_rw(g_base + MR_S, (void *)none, sizeof none, 1)) return -1;
    return live_write(gMR, N_LINES(gMR), 1);
}

/* The row of update_check.c, which reads settings.txt itself at the next start of Leonida: here it is only kept. */
static int up_get(void) {
    int i = cfg_index("Update check");
    check_value("Update check", CHECK_OK, "it asks on the home screen after the next start of Leonida, never in a game");
    return i < 0 ? -1 : g_cfg[i];
}
static int up_set(int v) { (void)v; return 0; }

struct orow {
    uint32_t title, val; const char *key, *name;
    const char *cfg[2];        /* settings.txt names: one = on / off; two = choices, value v turns cfg[v - 1] on */
    const char *const *vals;   /* value names for the log and notifications (NULL: off / on) */
    int (*get)(void);          /* live row: the state in the game (-1 = not known); NULL = start row */
    int (*set)(int v);         /* live row: switch, 0 = done, -2 = refused and the player was told why */
};
static const char *const OR_FPS[] = { "30 FPS (the game's)", "60 FPS", "40 FPS" };
static const char *const OR_RES[] = { "1440p (the game's)", "1080p", "720p" };
static const char *const OR_PRO[] = { "off", "with PSSR", "with TAA" };
static const char *const OR_MENU[] = { "on (the game's)", "off", "off, the radio plays on" };
static const struct orow OROWS[] = {
    { OWNTOG_TITLE_23, OWNTOG_VAL_23, "vip_frame_rate", "Frame rate", { "60 FPS", "40 FPS" }, OR_FPS, NULL, NULL },
    { OWNTOG_TITLE_24, OWNTOG_VAL_24, "vip_120hz", "120 Hz", { "120 Hz" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_25, OWNTOG_VAL_25, "vip_resolution", "Resolution", { "1080p", "720p" }, OR_RES, NULL, NULL },
    { OWNTOG_TITLE_26, OWNTOG_VAL_26, "vip_pro_preset", "PS5 Pro preset",
      { "PS5 preset on PS5 Pro with PSSR", "PS5 preset on PS5 Pro with TAA" }, OR_PRO, NULL, NULL },
    { OWNTOG_TITLE_27, OWNTOG_VAL_27, "vip_pssr_exposure", "PSSR auto exposure", { "PSSR auto exposure" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_29, OWNTOG_VAL_29, "vip_first_person", "First person", { "First person" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_30, OWNTOG_VAL_30, "vip_freecam", "Freecam", { "Freecam" }, NULL, fcr_get, fcr_set },
    { OWNTOG_TITLE_31, OWNTOG_VAL_31, "vip_weather_fix", "Weather fix", { "Weather fix" }, NULL, wfr_get, wfr_set },
    { OWNTOG_TITLE_32, OWNTOG_VAL_32, "vip_rain_fix", "Rain fix", { "Rain fix" }, NULL, rfr_get, rfr_set },
    { OWNTOG_TITLE_49, OWNTOG_VAL_49, "vip_water_sun", "Water sun fix", { "Water sun fix" }, NULL, wsr_get, wsr_set },
    { OWNTOG_TITLE_33, OWNTOG_VAL_33, "vip_no_criminal_profile", "No criminal profile", { "No criminal profile" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_34, OWNTOG_VAL_34, "vip_atm_steps", "ATM cash steps", { "ATM cash steps" }, NULL, atm_get, atm_set },
    { OWNTOG_TITLE_51, OWNTOG_VAL_51, "vip_cash_keypad", "Cash keypad", { "Cash keypad" }, NULL, kpr_get, kpr_set },
    { OWNTOG_TITLE_35, OWNTOG_VAL_35, "vip_smooth_steering", "Smooth steering", { "Smooth steering" }, NULL, ss_get, ss_set },
    { OWNTOG_TITLE_36, OWNTOG_VAL_36, "vip_custom_radio", "Custom radio", { "Custom radio" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_37, OWNTOG_VAL_37, "vip_close_game_fix", "Close game fix", { "Close game fix" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_38, OWNTOG_VAL_38, "vip_rp_vibration", "Remote Play vibration fix", { "Remote Play vibration fix" }, NULL, rpv_get, rpv_set },
    { OWNTOG_TITLE_39, OWNTOG_VAL_39, "vip_allow_recording", "Allow recording everywhere", { "Allow recording everywhere" }, NULL, rec_get, rec_set },
    { OWNTOG_TITLE_40, OWNTOG_VAL_40, "vip_store_notice", "Offline Store notice", { "Offline Store notice" }, NULL, sn_get, sn_set },
    { OWNTOG_TITLE_42, OWNTOG_VAL_42, "vip_no_clothing", "No clothing", { "No clothing" }, NULL, ncr_get, ncr_set },
    { OWNTOG_TITLE_52, OWNTOG_VAL_52, "vip_au_items", "Uncensored", { "Uncensored" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_43, OWNTOG_VAL_43, "vip_gore_bodies", "Gore dead bodies", { "Gore dead bodies" }, NULL, gdr_get, gdr_set },
    { OWNTOG_TITLE_45, OWNTOG_VAL_45, "vip_explosion_gore", "Explosion dismemberment", { "Explosion dismemberment" }, NULL, exr_get, exr_set },
    { OWNTOG_TITLE_50, OWNTOG_VAL_50, "vip_menu_music", "Menu music",
      { "Menu music off", "Menu music radio" }, OR_MENU, mm_get, mm_set },
    { OWNTOG_TITLE_41, OWNTOG_VAL_41, "vip_hidden_settings", "Unlock hidden settings", { "Unlock hidden settings" }, NULL, NULL, NULL },
    { OWNTOG_TITLE_53, OWNTOG_VAL_53, "vip_update_check", "Update check", { "Update check" }, NULL, up_get, up_set },
};
#define NOR (int)(sizeof OROWS / sizeof OROWS[0])
static int g_or_last[NOR];                     /* value shown at the last tick; -1 = not seen yet (reset per game) */
static int or_here(const struct orow *r) {     /* this version of the game has every setting of the row */
    for (int k = 0; k < 2 && r->cfg[k]; k++) {
        const struct pgroup *g = group_named(r->cfg[k]);
        if (!g || !supported_setting(g)) return 0;
    }
    return 1;
}
static int or_stored(const struct orow *r) {   /* settings.txt's value: the first choice that is on wins, as at a start */
    int a = cfg_index(r->cfg[0]), b = r->cfg[1] ? cfg_index(r->cfg[1]) : -1;
    if (a < 0 || (r->cfg[1] && b < 0)) return -1;
    return g_cfg[a] ? 1 : b >= 0 && g_cfg[b] ? 2 : 0;
}
static int or_store(const struct orow *r, int v, int live) {   /* 0 = settings.txt written */
    int bad = 0;
    for (int k = 0; k < 2 && r->cfg[k]; k++) {
        int i = cfg_index(r->cfg[k]), on = r->cfg[1] ? v == k + 1 : v != 0;
        if (i < 0) { bad = 1; continue; }
        if (live) g_on[i] = on;
        if (g_cfg[i] != on) { g_cfg[i] = on; bad |= cfg_set(r->cfg[k], on); }
    }
    return bad;
}
static const char *or_val(const struct orow *r, int v) { return r->vals ? r->vals[v] : v ? "on" : "off"; }
static void orow_tick(void) {
    cfg_follow(sizeof GROUPS / sizeof GROUPS[0]);
    for (int i = 0; i < NOR; i++) {
        const struct orow *r = &OROWS[i];
        if (!or_here(r)) continue;
        if (!row_here(r->title, joaat_l(r->key))) { g_or_last[i] = -1; continue; }
        uint32_t max = r->cfg[1] ? 2 : 1, v = 0;
        int cur = r->get ? r->get() : or_stored(r);
        if (g_or_last[i] < 0) {                            /* first sight: what is in the game, or settings.txt */
            v = (uint32_t)cur;
            if (cur >= 0 && !phys_rw(g_base + r->val, &v, 4, 1)) g_or_last[i] = cur;
            continue;
        }
        if (phys_rw(g_base + r->val, &v, 4, 0)) continue;
        if (v > max) { v = max; phys_rw(g_base + r->val, &v, 4, 1); }
        if ((int)v == g_or_last[i]) {                      /* the row as we left it: follow the game's own state */
            if (cur >= 0 && cur != g_or_last[i]) {
                v = (uint32_t)cur;
                if (!phys_rw(g_base + r->val, &v, 4, 1)) { g_or_last[i] = cur; lg("%s row: now %s (%s)", r->name, or_val(r, cur), r->get ? "changed in the game" : "settings.txt edited"); }
            }
            continue;
        }
        int failed = cur < 0 ? -1 : 0;                     /* cur < 0: the game's bytes are neither ours nor its own */
        if (!failed && r->get && (int)v != cur) failed = r->set((int)v);
        if (failed) {                                      /* not switched: the row goes back */
            lg("%s row: %s %s (state %d)", r->name, or_val(r, (int)v), failed == -2 ? "not possible right now" : "FAILED", cur);
            if (failed != -2) notify("%s: not switched (see payload.log)", r->name);
            int back = r->get ? r->get() : cur;
            v = (uint32_t)(back < 0 ? g_or_last[i] : back);
            phys_rw(g_base + r->val, &v, 4, 1);
            g_or_last[i] = (int)v;
            continue;
        }
        g_or_last[i] = (int)v;
        check_row(r->name, or_val(r, (int)v));
        int w = or_store(r, (int)v, r->get != NULL);
        lg("%s row: %s%s%s", r->name, or_val(r, (int)v), r->get ? "" : " from the next game start", w ? " (settings.txt NOT written)" : "");
        if (w) notify("%s %s, but settings.txt was not written (see payload.log)", r->name, or_val(r, (int)v));
        else if (r->get) notify("%s %s", r->name, or_val(r, (int)v));
        else if (!v && !strcmp(r->cfg[0], "Unlock hidden settings")) {
            int ri = cfg_index("Custom radio");
            notify("LEONIDA tab off from the next game start%s. Unlock hidden settings=1 in settings.txt brings it back.",
                   ri >= 0 && g_cfg[ri] ? " (Custom radio on keeps it)" : "");
        } else if (!v && !strcmp(r->cfg[0], "Uncensored") && uc_here()) notify("Uncensored off from the next game start. A save you load then loses its items.");
        else notify("%s %s from the next game start", r->name, or_val(r, (int)v));
    }
}
/* ---- LEONIDA > Camera > "Third Person FOV" (uint 0..74): the First Person FOV row's mapping, 0 = Off = 100 %, else
   30 + 5 v %. The row and fov.txt follow each other: a row change writes fov.txt (fov_tick applies it within a
   second and notifies), an edit of fov.txt moves the row. While the FOV view cave is not in the game (FOV=0 at the
   start, or Ultrawide on) the value waits in fov.txt; a change then also sets FOV=1 for the next start. */
static int g_tpfov_last = -1, g_tpfov_file = -1;
static uint32_t tpfov_row(int pct) {
    if (pct == 100) return 0;
    int v = (pct - 30 + 2) / 5;
    return v < 1 ? 1u : v > (int)FPFOV_MAX ? FPFOV_MAX : (uint32_t)v;
}
static void tpfov_tick(int pct) {
    if (!g_game || !row_here(OWNTOG_TITLE_28, joaat_l("vip_tp_fov"))) { g_tpfov_last = -1; return; }
    uint32_t v = 0;
    if (g_tpfov_last < 0 || pct != g_tpfov_file) {         /* first sight, or fov.txt edited: the file into the row */
        v = tpfov_row(pct);
        if (!phys_rw(g_base + OWNTOG_VAL_28, &v, 4, 1)) { g_tpfov_last = (int)v; g_tpfov_file = pct; }
        return;
    }
    if (phys_rw(g_base + OWNTOG_VAL_28, &v, 4, 0)) return;
    if (v > FPFOV_MAX) { v = FPFOV_MAX; phys_rw(g_base + OWNTOG_VAL_28, &v, 4, 1); }
    if ((int)v == g_tpfov_last) return;
    int want = v ? (int)(30 + 5 * v) : 100;
    g_tpfov_last = (int)v;
    if (file_set(FOVCFG, "fov", want)) { lg("Third person FOV row: %d%%, " FOVCFG " NOT written", want); return; }
    g_tpfov_file = want;
    check_row("Third Person FOV", want == 100 ? "off" : "changed");
    lg("Third person FOV row: %d%% (%s)", want, g_cave ? "now" : "view cave not in this game");
    if (g_cave) return;                                    /* fov_tick applies it and notifies */
    int fi = cfg_index("FOV");
    if (fi >= 0 && !g_cfg[fi]) { g_cfg[fi] = 1; if (cfg_set("FOV", 1)) lg("  settings.txt NOT written"); }
    notify("Third person FOV %d%% (not used while Ultrawide is on; else from the next game start)", want);
}
/* ---- LEONIDA > World > "Dismemberment" (uint 0..100): 0 = the game's own chance (gDM out), else a weapon hit takes a limb
   off with at least that chance in percent. The value is kept in dismemberment.txt (no file = 0) and applied once per
   game when the own block is there, with or without the tab. */
#define DM_CH   0xE812040u                             /* float 0..1, read by asm/gore_cut.asm */
#define DM_MAX  100u
#define DM_FILE DIR_ "/dismemberment.txt"
static int g_dm = -1, g_dm_row = -1;                   /* percent in this game, value shown in the row; -1 = not yet */
static uint32_t g_dm_refused;                          /* percent of dismemberment.txt that did not go in, for the log */
static uint32_t dm_saved(void) {
    FILE *f = fopen(DM_FILE, "r"); int v = 0;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = 0; fclose(f); }
    return g_only_tab || v < 0 || v > (int)DM_MAX ? 0u : (uint32_t)v;
}
static int dm_save(uint32_t v) {
    FILE *f = fopen(DM_FILE, "w");
    if (!f) return -1;
    int r = fprintf(f, "%u\n", v) < 0;
    return fclose(f) || r ? -1 : 0;
}
static int dm_apply(uint32_t v) {                      /* the chance first, then the code that reads it */
    const int n = N_LINES(gDM);
    float chance = (float)v / 100.0f;
    int st = live_state(gDM, n);
    if (st < 0) return -1;
    if (v && phys_rw(g_base + DM_CH, &chance, 4, 1)) return -1;
    return (v != 0) == st ? 0 : live_write(gDM, n, v != 0);
}
static void dm_tick(void) {
    if (g_dm < 0) {
        uint32_t v = dm_saved();
        int r = dm_apply(v);
        g_dm = r ? 0 : (int)v;
        g_dm_refused = r ? v : 0;
        if (v) lg("Dismemberment: %u%%%s", v, r ? " NOT applied (bytes not as expected)" : "");
        if (r) notify("Dismemberment: not switched on (see payload.log)");
    }
    if (g_dm > 0) {
        float c = 0;
        int ok = !phys_rw(g_base + DM_CH, &c, 4, 0) && (int)(c * 100.0f + 0.5f) == g_dm && live_state(gDM, N_LINES(gDM)) == 1;
        check_value("Dismemberment", ok, "%d%% wanted, the game holds %d%%", g_dm, c >= 0 && c <= 1 ? (int)(c * 100.0f + 0.5f) : -1);
    } else if (g_dm_refused) check_value("Dismemberment", CHECK_WRONG, "%u%% wanted, not in: other code is in its place", g_dm_refused);
    else check_value("Dismemberment", live_state(gDM, N_LINES(gDM)) != 1, "off");
    if (!g_tab_ready || !row_here(OWNTOG_TITLE_44, joaat_l("vip_dismemberment"))) { g_dm_row = -1; return; }
    uint32_t v = (uint32_t)g_dm;
    if (g_dm_row < 0) { if (!phys_rw(g_base + OWNTOG_VAL_44, &v, 4, 1)) g_dm_row = g_dm; return; }
    if (phys_rw(g_base + OWNTOG_VAL_44, &v, 4, 0) || (int)v == g_dm_row) return;
    if (v > DM_MAX) v = DM_MAX;
    int r = dm_apply(v);
    if (r) v = (uint32_t)g_dm;                         /* not switched: the row goes back */
    phys_rw(g_base + OWNTOG_VAL_44, &v, 4, 1);
    g_dm = g_dm_row = (int)v;
    if (!r) g_dm_refused = 0;
    if (r) { lg("Dismemberment row: FAILED (bytes not as expected)"); notify("Dismemberment: not switched (see payload.log)"); return; }
    int w = dm_save(v);
    check_row("Dismemberment", v ? "changed" : "off");
    lg("Dismemberment row: %u%%%s", v, w ? " (" DM_FILE " NOT written)" : "");
    if (v) notify("Dismemberment %u%%", v); else notify("Dismemberment off (the game's own chance)");
}
static void rows_tick(void) {
    tog_tick();
    if (IS_HERE(gW21)) uw_tick();
    orow_tick();
    world_tick();
}
#include "look.h"
#include "safe_start.h"
#include "ui_module.h"
/* ------------------------------------------------------------ resident loop */
/* once a second while the game runs: make the own memory block once the game has finished starting (timecycle modifier
   table filled and the same count two seconds running), then apply the enabled patches that live in it. A try that
   did not finish (OWN_LATER) is made again with a backoff while the game runs; everything that uses the block waits
   (g_own_pending) and comes up when it is made. Only after the last try do those mods go off, with one notification. */
static int g_own_last_n = -1;                           /* own_tick: modifier count at the last check (reset per game) */
/* Before installing the tab in the own block, check every byte between its
   first and last records, including zero gaps. Return 0 for empty or ours,
   1 for foreign bytes, -1 on a read failure. */
static int tab_area(uint64_t base, uint32_t *at, uint8_t *byte) {
    static uint8_t want[TAB_HI - TAB_LO], cur[TAB_HI - TAB_LO];
    uint32_t lo = TAB_HI, hi = TAB_LO;
    memset(want, 0, sizeof want);
    for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++) {
        const struct pline *l = &g_names[i];
        if (l->rva < TAB_LO || l->rva + l->n > TAB_HI) continue;
        hexb(l->new_, want + (l->rva - TAB_LO), (int)l->n);
        if (l->rva < lo) lo = l->rva;
        if (l->rva + l->n > hi) hi = l->rva + l->n;
    }
    if (lo >= hi) return 0;
    if (phys_rw(base + lo, cur + (lo - TAB_LO), hi - lo, 0)) return -1;
    for (uint32_t a = lo; a < hi; a++) {
        uint8_t c = cur[a - TAB_LO];
        if (c && c != want[a - TAB_LO]) { *at = a; *byte = c; return 1; }
    }
    return 0;
}
/* The tab's lines are neither all the game's nor all ours: 1 = another Leonida build's tab is in this game (Leonida
   updated while the game runs). It has row records at places of ours, but its labels, lists or records differ. The
   row objects (104 bytes) are left out: the game writes into them. */
static int tab_other_build(uint64_t base) {
    static const uint8_t SIG[8] = { 0xfe, 0xed, 0xc8, 0xf2, 0xfe, 0xed, 0xc8, 0xf2 };   /* row record start */
    static uint8_t want[2048], cur[2048];
    int records = 0, differs = 0;
    for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++) {
        const struct pline *l = &g_names[i];
        if (l->rva < TAB_LO || l->rva + l->n > TAB_HI || l->n == 104) continue;
        hexb(l->new_, want, sizeof want);
        if (phys_rw(base + l->rva, cur, l->n, 0)) return 0;
        records += l->n >= sizeof SIG && !memcmp(cur, SIG, sizeof SIG);
        differs |= memcmp(cur, want, l->n) != 0;
    }
    return records && differs;
}

static void own_tick(void) {
    if (!g_own_pending) { g_own_last_n = -1; return; }
    if (!g_own_tries) {                                 /* first try: once the game has finished starting */
        struct cf_mem m = { cf_prd, cf_pwr, NULL, g_base };
        int n = cf_mods_count(&m);
        if (n <= 0 || n != g_own_last_n) { g_own_last_n = n; return; }
    } else if (now_ms() < g_own_retry_at) return;
    int r = own_ensure(g_pid, g_base);
    if (g_own_gone) return;                             /* game closed mid set-up: game_loop ends, the next game starts over */
    if (r < 0 && ++g_own_tries < OWN_TRIES) {           /* mods in the block (and the rows that use it) keep waiting */
        int64_t d = 1000LL << (g_own_tries - 1);        /* 1, 2, 4, 8, 16 s */
        g_own_retry_at = now_ms() + d;
        lg("Own block: try %d of %d did not finish: again in %lld s", g_own_tries, OWN_TRIES, (long long)(d / 1000));
        return;
    }
    if (r < 0) { lg("Own block: not made after %d tries: mods in the block are off this game", OWN_TRIES); r = 0; }
    g_own_pending = 0; g_own_last_n = -1;
    int ng = sizeof GROUPS / sizeof GROUPS[0], ok = 0, bad = 0, tab_on = 0;
    const char *tab_why = NULL;                         /* the LEONIDA tab was wanted and left out: why, for the note */
    for (int i = 0; i < ng; i++) {
        const struct pgroup *g = &GROUPS[i];
        if (own_gone(g_pid)) return;                    /* game closed: never write through its page tables */
        if (!g_on[i] || !in_own(g)) continue;
        if (g->l == g_names) tab_on = 1;
        if (g->l == g_names && (!g_own || g_base != 0x400000)) {
            lg("LEONIDA tab skipped (requires its own block and eboot base 0x400000)");
            if (g_own) tab_why = "the game is loaded at an unusual address";
            bad++; continue;
        }
        if (g->l == gCA) {
            int r = g_own ? ca_on() : -1;
            if (g_own_gone) return;
            if (r == 2) { lg("%s: HQ Cash Control has the pad hook in this game: left to it", g->name); check_left(g->name, "HQ Cash Control has the pad hook in this game"); continue; }
            if (r < 0) { lg("%s: SKIPPED (own memory block %s)", g->name, g_own ? "there" : "not made"); bad++; continue; }
            lg(r ? "%s: already in place (own memory block)" : "%s: applied (own memory block)", g->name);
            ok += !r;
            continue;
        }
        int st = !g_own ? S_FAIL : g->l == gSN ? sn_state() : group_state(g_base, g);
        if (st == S_MIXED && g->l != gCA && g->l != g_names && live_state(g->l, g->n) == 0) st = S_ORIG;   /* row-switched off */
        if (st == S_DONE) {
            lg("%s: already in place (own memory block)", g->name);
            if (g->l == g_names) g_tab_ready = 1;
            if (g->l == gCRG) g_stations_ready = 1;
            if (g->l == gSN) {                           /* payload restarted mid-game: follow store.txt again */
                store_text_write();
                phys_rw(g_base + ST_COUNT, &g_store_count, 4, 0);   /* boxes already shown: no stale "shown" line */
            }
            continue;
        }
        if (g->l == g_names && st == S_ORIG) {
            uint32_t at = 0; uint8_t byte = 0;
            int ta = tab_area(g_base, &at, &byte);
            if (ta) {
                lg("LEONIDA tab skipped (unreadable or occupied, rva %x byte %02x)", at, byte);
                tab_why = ta < 0 ? "its memory could not be read"
                        : "another mod uses its memory";
                bad++; continue;
            }
        }
        if (g->l == gSN && st == S_ORIG && store_text_write()) { lg("%s: SKIPPED (no text)", g->name); bad++; continue; }
        if (g->l == gSS && st == S_MIXED && !g_odd_rva) st = S_ORIG;   /* each line original or ours (cave in, hook not): write both again */
        if (g->l == gSS && st == S_MIXED) {              /* another mod's bytes at the site or in the cave */
            uint8_t b[5] = {0};
            phys_rw(g_base + gSS[1].rva, b, 5, 0);
            lg("%s: SKIPPED (rva %x is neither original nor ours; the stick store at rva %x holds %02x%02x%02x%02x%02x)",
               g->name, g_odd_rva, gSS[1].rva, b[0], b[1], b[2], b[3], b[4]);
            bad++; continue;
        }
        if (g->l == gFC && st == S_ORIG && !fc_place_ok()) { lg("%s: SKIPPED (its place in memory is not free)", g->name); bad++; continue; }
        if (st != S_ORIG || (g->l == gSS ? ss_apply() : g->l == gNC || g->l == gFC || g->l == gCAK ? live_write(g->l, g->n, 1) :
                             g->l == gMR ? mm_set(2) : apply_group(g_base, g))) {
            lg("%s: SKIPPED (own memory block %s, state %d)", g->name, g_own ? "there" : "not made", st);
            if (g->l == g_names && g_own) {
                int other = st == S_MIXED && tab_other_build(g_base);
                tab_why = st != S_MIXED ? "its memory could not be read or written"
                        : other ? "the tab of another Leonida version is in this game. Restart GTA VI to get this one"
                        : "another mod changed its memory";
                if (other) check_left(g->name, "the tab of another Leonida version is in this game, until the next start of the game");
            }
            bad++; continue;
        }
        if (g->l == g_names) g_tab_ready = 1;
        if (g->l == gCRG) g_stations_ready = 1;
        lg("%s: applied (own memory block)", g->name); ok++;
    }
    if (g_stations_ready && radio_wanted()) radio_attach();   /* the station, playback and controls need no tab */
    if (ok) { memset(g_tog_last, 0xff, sizeof g_tog_last); memset(g_or_last, 0xff, sizeof g_or_last); }   /* LEONIDA rows show the new state */
    if (!g_own && tab_on) notify("LEONIDA tab not available this game: %s, so the mods that use its memory block are off "
                                 "too (see payload.log).", g_ol_taken ? "another mod's code (a cheat?) is in the place its loader needs"
                                                                      : "its memory block could not be made");
    else if (!g_own) notify("own memory block failed (see payload.log): the mods that use it are off this game.");
    else if (tab_why) notify("LEONIDA tab not available this game: %s.%s", tab_why,
                             bad > 1 ? " Some other patches could not be added either (see payload.log)." : "");
    else if (bad) notify("%d patches could not be added (see payload.log)", bad);
}
static void fov_tick(void) {
    int t, p;
    if (g_tab_ready) fpfov_tick();
    if (IS_HERE(gSN)) store_tick();
    fov_read(&t, &p);
    if (g_tab_ready) { rows_tick(); tpfov_tick(t); }
    if (g_own) { if (IS_HERE(gDM)) dm_tick(); nc_tick(); }
    if (IS_HERE(gGY) && g_own) gy_tick();
    if (g_game && g_cave && g_mem_t) {
        uint32_t third = 0, first_p = 0;
        int r = phys_rw(g_base + FOV_S, &third, 4, 0) | phys_rw(g_base + FOV_SFP, &first_p, 4, 0);
        check_value("FOV", !r && (int)third == g_mem_t && (int)first_p == g_mem_p, "third person %d%%, first person %d%%, the game holds %u and %u",
                    g_mem_t, g_mem_p, third, first_p);
    } else check_none("FOV");
    if (!g_game || !g_cave || (t == g_mem_t && p == g_mem_p)) return;
    int first = !g_mem_t, tch = t != g_mem_t;
    if (!fov_write(t, p)) {
        if (!first && tch) notify("FOV %d%%", t);   /* fov.txt edit while playing (the FP row notifies itself) */
        lg("FOV: third person %d%%, first person %d%%", t, p);
    } else { g_mem_t = t; g_mem_p = p; }                           /* failed: do not retry every second */
}
/* Follow fov.txt only while this build's complete FOV group is present. */
static void game_loop(pid_t pid, uint64_t base, const struct pgroup *fovg) {
    int64_t cave_at = 0;
    const int steering = cfg_index("Smooth steering");
    int steering_seen = 0;
    g_pid = pid; g_base = base; g_game = 1; g_cave = 0; g_mem_t = g_mem_p = 0; memset(g_tog_last, 0xff, sizeof g_tog_last); memset(g_or_last, 0xff, sizeof g_or_last); g_tpfov_last = g_tpfov_file = -1; g_uw_last = -1; g_dm = g_dm_row = -1; nc_new_game(); g_hz_state = 0; g_hz_nre = 0; g_fc_init = 0; g_gy_init = 0;
    g_gyr_last = -1; g_fpfov_last = -1;                   /* new game: the rows start empty, put the saved values back */
    radio_new_game();
    cf_reset();
    world_new_game();
    ca_reset();
    look_new_game();
    um_new_game();
    g_guard_told = 0;
    for (;;) {
        int64_t t0 = now_ms();
        if (find_gta() != g_pid || proc_cr3(g_pid) != g_cr3) break;
        if (fovg && t0 >= cave_at) {
            cave_at = t0 + 5000;
            int c = group_state(g_base, fovg) == S_DONE;
            if (c != g_cave) lg(c ? "FOV: view cave present, following " FOVCFG : "FOV: view cave not present, nothing is written");
            g_cave = c;
        }
        if (g_own_pending) own_tick();
        if (g_own_gone) break;                         /* the set-up saw the game close: no tick may walk its page tables */
        guard_tick();
        hz_guard();
        ic_guard();
        rain_tick();   /* data only, checks the filtered Rain fix setting */
        wf_tick();     /* also checks the filtered Weather fix setting */
        hz_tick();
        if (IS_HERE(gFC)) fc_tick();
        if (g_own && steering >= 0 && g_on[steering]) {
            uint32_t frames = 0;
            if (!phys_rw(g_base + 0xE803888u, &frames, sizeof frames, 0)) check_ran("Smooth steering", frames);
            if (frames && !steering_seen) {
                lg("Smooth steering: curve active on %u vehicle frames", frames);
                steering_seen = 1;
            }
        }
        fov_tick();
        if (g_stations_ready) rc_tick();
        world_check();
        if (!g_ca.drive) look_tick();       /* no CHECK over an open cash screen */
        safe_tick();
        um_tick();
        int alive = 1;
        int64_t fast_at = now_ms() + 250, cf_at = 0, pad_at = 0;
        for (int64_t wait; (wait = t0 + 1000 - now_ms()) > 0;) {   /* pad every 50 ms, Color filter every 100 ms, rc_fast every 250 ms */
            int nap = g_ca.op.phase ? 1 : g_ca.drive ? 4 : 50;     /* ATM picker open: ca_fast every 4 ms, 1 ms during a step */
            usleep((useconds_t)(wait < nap ? wait : nap) * 1000);
            if (proc_cr3(g_pid) != g_cr3) { alive = 0; break; }   /* game gone: never walk its freed page tables */
            if (!g_ca.drive) ws_tick();
            if (g_own_gone) { alive = 0; break; }                  /* it closed during the shader search */
            if (!g_ca.drive) check_step();                         /* a slice of a CHECK that runs */
            uc_look();
            if (!g_own) continue;
            if (IS_HERE(gCA)) ca_fast();
            if (g_ca.drive && now_ms() < pad_at) continue;         /* the 50 ms ticks keep their own clock */
            pad_at = now_ms() + 50;
            if (IS_HERE(gCA)) ca_tick();
            if (g_tab_ready && IS_HERE(gCFS) && now_ms() >= cf_at) { cf_at = now_ms() + 100; cf_tick(); }
            if (!g_stations_ready) continue;
            /* LEONIDA > Radio > Radio Volume row -> player "vol N": every 50 ms, so quick presses come one step at a time (#278) */
            if (g_tab_ready) radvol_tick();
            rc_pad();
            if (g_tab_ready && g_game && radio_label_live()) ri_label();   /* new song text within 50 ms (was 250 ms) */
            lv_tick();
            if (now_ms() >= fast_at) { fast_at = now_ms() + 250; rc_fast(); }
        }
        if (!alive) break;
    }
    look_end();
    g_game = g_cave = 0; g_mem_t = g_mem_p = 0; g_own = g_own_pending = g_own_tries = g_own_mapped = g_own_claimed = g_own_gone = 0;
    radio_game_closed();
    lg("GTA VI closed: waiting for the next launch");
}

static int patch_game(uint64_t base, int n) {
    g_tab_ready = g_stations_ready = 0;
    g_own = g_own_pending = 0; g_own_tries = g_own_mapped = g_own_claimed = g_own_gone = 0; g_own_last_n = -1;
    for (int i = 0; i < n; i++)
        if (g_on[i] && in_own(&GROUPS[i])) g_own_pending = 1;
    if (g_uc.in_at) g_own_pending = 1;                  /* Uncensored is in: the baggie's code (baggie.h) */
    if (IS_HERE(gDM) && dm_saved()) g_own_pending = 1;                  /* Dismemberment has no settings.txt line */
    if (ws_needs_block(base)) g_own_pending = 1;        /* its mark is there, but none of its code */
    names_site_reset(base);                             /* also with Custom radio off: an earlier run may have left its jump */

    int ok = 0, already = 0, skipped = 0, later = 0;
    int st[48], xi = -1, xr = 0;   /* Close game fix: its group index once written in the wait below, apply result */
    int64_t xage = 0;              /* and the game's age then */
    /* wait until the code is loaded: every group either original or already patched (max 60 s). In a game that was
       already running its code is loaded, so a mixed group will stay mixed: 2 s, then on (it is skipped below).
       The Close game fix is written inside this wait, the moment its byte reads original: it must be in before the
       game's save test mount (about 8 s after launch; console test 1, CE-108255-1 at Close Game), so no other group,
       mixed or not yet loaded, may hold it up. */
    int64_t w0 = now_ms(), mixed_since = -1;
    uint32_t taken[48] = {0};      /* a cave with another mod's code: it will not change, so nothing waits for it */
    while (now_ms() - w0 < 60000) {
        if (proc_cr3(g_pid) != g_cr3) return -1;
        uc_look();                                             /* too late is said now, not after the wait */
        safe_asked_tick();                                     /* and the safe start knows it if the player closes the game in here */
        int fail = 0, mixed = 0;
        for (int i = 0; i < n; i++) {
            if (!g_on[i] || !GROUPS[i].n || GROUPS[i].l == gHZ || GROUPS[i].l == gUC || in_own(&GROUPS[i])) continue;
            st[i] = group_state(base, &GROUPS[i]);
            if (GROUPS[i].l == gX && st[i] == S_ORIG && xi < 0) {
                if (proc_cr3(g_pid) != g_cr3) return -1;
                xi = i; xr = apply_group(base, &GROUPS[i]); xage = gta_age_ms();
                if (!xr) { st[i] = S_DONE; lg("%s: applied, first (%lld ms after GTA started)", GROUPS[i].name, (long long)xage); }
            }
            if (st[i] == S_MIXED) taken[i] = cave_foreign(base, &GROUPS[i]);
            fail |= st[i] == S_FAIL; mixed |= st[i] == S_MIXED && !taken[i];
        }
        if (!fail && !mixed) break;
        if (fail || !mixed) mixed_since = -1;
        else if (mixed_since < 0) mixed_since = now_ms();
        else if (g_late && now_ms() - mixed_since >= 2000) break;
        usleep(20000);
    }
    if (now_ms() - w0 >= 2000) lg("waited %lld ms for the game's code", (long long)(now_ms() - w0));
    for (int i = 0; i < n; i++) {
        const struct pgroup *g = &GROUPS[i];
        if (!g_on[i]) continue;
        if (proc_cr3(g_pid) != g_cr3) return -1;
        if (i == xi) {                    /* Close game fix, written in the wait above */
            if (xr) { skipped++; continue; }
            ok++;
            if (xage >= GTA_SAVE_MOUNT_MS) {   /* console test 1, launch B: CE-108255-1 at Close Game */
                lg("%s: came late. The game mounts its save test slot about 8 s after it starts; mounted before this byte"
                   " changed, the slot's update stays open and blocks the suspend at Close Game (SYSTEM_SUSPEND_BLOCK_TIMEOUT,"
                   " CE-108255-1).%s The next GTA start is covered.", g->name, uc_lost() ? "" : " Save before closing.");
                /* with Uncensored lost the player is asked to close now: saving first would take the items out of the save */
                if (!uc_lost() && g_found_running) late_note("Close Game may crash (save first)");
                else if (!uc_lost()) notify("the Close game fix came %lld s after GTA started: Close Game may end in CE-108255-1, save first", (long long)(xage / 1000));
            }
            continue;
        }
        if (g->l == gV) {                 /* FOV and Ultrawide share the projection hook: Ultrawide wins */
            int uw = 0;
            for (int j = 0; j < n; j++) if (g_on[j] && (GROUPS[j].l == gW21 || GROUPS[j].l == gW32)) uw = 1;
            if (uw) { lg("%s: off (an Ultrawide patch is on; they can't be used together)", g->name); continue; }
        }
        if (g->l == gHZ) {  /* only hz_install can install this group */
            if (!g_hz_off) ok++;
            else {
                lg("%s: not this launch (%s)", g->name, g_hz_off);
                if (g_hz_off == HZ_LATE) late_note("no 120 Hz");
            }
            continue;
        }
        if (g->l == gUC) {  /* only uc_install can install this group */
            if (!g_uc_off) { ok++; continue; }
            uint32_t w = 0;
            phys_rw(base + REGION_WORD, &w, 4, 0);
            lg("%s: not this launch (%s); title %s, region word 0x%x", g->name, g_uc_off, g_gta_title, w);
            continue;
        }
        if (!strcmp(g->name, "Update check")) continue;      /* update_check.c: nothing to do in a game */
        if (!g->n) { lg("%s: later, done by the payload once the game has started (data, no code bytes)", g->name); later++; continue; }
        if (in_own(g)) { lg("%s: later, once the game has started (own memory block)", g->name); later++; continue; }
        if (st[i] == S_ORIG) st[i] = group_state(base, g);   /* re-check: an earlier patch may share these bytes */
        if (st[i] == S_MIXED && live_state(g->l, g->n) == 0) st[i] = S_ORIG;   /* a LEONIDA row switched it off: caves stay */
        if (st[i] == S_DONE) { lg("%s: already in place", g->name); already++; continue; }
        if (g->l == g40 && st[i] == S_ORIG) {   /* only once 120 Hz is on (fps40_in) */
            if (!g_hz_off) { lg("%s: later, once 120 Hz is on (at 60 Hz it would run at 20 FPS)", g->name); g_40_wait = 1; later++; continue; }
            fps40_left_out(g_hz_off);
            if (g_hz_off == HZ_LATE) late_note("no 40 FPS");
            else notify("40 FPS left out: it needs 120 Hz (%s). The game runs at 30.", g_hz_off);
            continue;
        }
        if (st[i] == S_MIXED && taken[i]) {
            lg("%s: SKIPPED (another mod's code is in its place, rva %x)", g->name, taken[i]);
            taken_note(g->name);
            skipped++; continue;
        }
        if (st[i] != S_ORIG) {
            if (st[i] == S_MIXED && group_state(base, g) == S_MIXED && g_odd_rva)
                lg("%s: SKIPPED (bytes are not " GAME_VERSION " originals, state 2: rva %x is neither original nor ours)", g->name, g_odd_rva);
            else lg("%s: SKIPPED (bytes are not " GAME_VERSION " originals, state %d)", g->name, st[i]);
            skipped++; continue;
        }
        if (HAS_DATA_LOOK && g->l == gV && lines_state(&gV[0], 1) == S_ORIG && !bss_free(FOV_S, 0xC)) {
            lg("%s: SKIPPED (its place in memory is not free)", g->name); skipped++; continue;
        }
        if (proc_cr3(g_pid) != g_cr3) return -1;
        if (apply_group(base, g)) { skipped++; continue; }
        lg("%s: applied", g->name); ok++;
        if (g->l == gNB) {                     /* No Bloom alone needs No lens flare's force lines (shared) */
            struct pgroup f = { "", 0, NB_FORCE_LINES, NB_FORCE };
            if (group_state(base, &f) == S_ORIG && !apply_group(base, &f)) lg("No Bloom: force lines added");
        }
        if (!strcmp(g->name, "60 FPS")) {   /* game already running: refresh the frame time it computed at 30 */
            uint32_t us = 1000000 / FPS;
            if (frame_data_ok()) phys_rw(base + FRAME_US, &us, 4, 1);
        }
    }
    if (skipped) notify("%d patches in place, %d skipped (see /data/leonida-ee/payload.log)", ok + already, skipped);
    else if (!ok && already) notify("%d patches already in place (an earlier run patched this game)", already);
    else notify("%d patches applied", ok + already);
    lg("done: %d applied, %d already, %d skipped, %d later", ok, already, skipped, later);
    taken_tell();
    if (g_late_note[0]) notify("started after GTA, so %s. See payload.log.", g_late_note);   /* the PS5 toast is short */
    return 0;
}

static int g_cash_told;                  /* once per payload run */
/* One launch of the game, from its version check to its end. Every launch is patched again, and fov.txt is followed while
   the game runs. */
static void run_game(pid_t pid, uint64_t base, uint64_t cr3) {
    const int ng = sizeof GROUPS / sizeof GROUPS[0];
    const struct pgroup *fovg = NULL;
    for (int i = 0; i < ng; i++) if (!strcmp(GROUPS[i].name, "FOV")) fovg = &GROUPS[i];
    g_pid = pid;
    g_base = 0;
    g_cr3 = cr3;
    uc_new_game();
    g_late = gta_age_ms() >= GTA_STARTED_MS;
    /* Uncensored has to be in before the game's own start. So the settings are read once without a word and the game is stopped
       here, before load_config and look_top write their lines: each one takes time. */
    for (int i = 0; i < ng; i++) g_cfg[i] = GROUPS[i].def;
    g_cfg_mtime = -1;
    cfg_follow(ng);
    memcpy(g_on, g_cfg, sizeof g_on);
    int held = uc_wanted() && !g_late && proc_cr3(pid) == g_cr3 && !kill(pid, SIGSTOP);
    load_config(ng);
    memcpy(g_cfg, g_on, sizeof g_cfg);
    look_top();
    g_cfg_mtime = -1;                    /* cfg_follow reads it once more: the lines load_config added */
    for (int i = 0; i < ng; i++) {
        if (g_on[i] && !supported_setting(&GROUPS[i])) {
            lg("%s: left out, this build does not have it for " GAME_VERSION, GROUPS[i].name);
            g_on[i] = 0;
            if (!g_cash_told && (GROUPS[i].l == gCA || GROUPS[i].l == gCAK)) {   /* 1.2.0 had the ATM steps on 01.002.001 */
                g_cash_told = 1;
                notify("Cash Steps and Cash Keypad are not in this version of Leonida yet for GTA VI " GAME_VERSION ". Your setting is kept.");
            }
        }
    }
    int tab = cfg_index("Unlock hidden settings");
    if (radio_wanted() && tab >= 0 && !g_on[tab] && supported_setting(&GROUPS[tab])) {
        lg("Custom radio needs the LEONIDA tab for station labels. Enabling the tab for this launch.");
        g_on[tab] = 1;
    }
    if (proc_cr3(pid) != g_cr3 || eboot_base(pid) != base) {
        if (held) kill(pid, SIGCONT);
        return;
    }
    if (HAS_DATA_LOOK) {
        int look = look_all(pid, base, held);
        if (look) {
            if (held) kill(pid, SIGCONT);
            if (proc_cr3(pid) != g_cr3) return;
            if (look == LOOK_OLDER) notify("Leonida 1.2.0 has already changed this GTA VI. Take 1.2.0 out of the autoload list and restart GTA VI.");
            else notify("this GTA VI is not as expected in several places, so nothing was changed. Take other mods and older versions "
                   "of Leonida out, then restart the console (see payload.log).");
            uc_tell();                                         /* no safe_asked: nothing went in, and the mark, if any, is an older game's */
            while (find_gta() == pid) usleep(100000);
            return;
        }
        safe_begin();
    }
    g_hz_off = hz_wanted() ? NULL : "120 Hz is off in settings.txt"; g_late_note[0] = g_taken[0] = 0; g_40_wait = 0;
    if (held || ((uc_wanted() || hz_wanted()) && !kill(pid, SIGSTOP))) {   /* early, before the game opens the screen / sets up memory */
        if (uc_wanted()) uc_install(pid, base);
        if (hz_wanted()) hz_install(pid, base);
        kill(pid, SIGCONT);
    }
    if (proc_cr3(pid) != g_cr3 || eboot_base(pid) != base) return;
    g_base = base;
    if (!g_uc.in_at && uc_tell()) safe_asked();                /* patch_game may wait up to a minute for the game's code */
    if (!g_hz_off && !hz_installed()) g_hz_off = "screen hook unavailable";
    if (!patch_game(base, ng)) game_loop(pid, base, fovg);
    uc_end();
}
static int settings_here(void) {
    int n = 0;
    if (!GAME_READY) return 0;
    for (size_t i = 0; i < sizeof GROUPS / sizeof GROUPS[0]; i++) n += supported_setting(&GROUPS[i]);
    return n;
}
extern const struct game_core GAME_CORE __attribute__((visibility("hidden")));
const struct game_core GAME_CORE = {
    GAME_VERSION, game_signatures, sizeof game_signatures / sizeof game_signatures[0], settings_here, run_game
};
