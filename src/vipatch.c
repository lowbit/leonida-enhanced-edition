/* Leonida Enhanced Edition: patches Grand Theft Auto VI (PPSA38500 v01.002.001) in memory, without PS Patch System.
 * Based on VI-Patch 1.9.5 by ZiZc3 and its contributors (README.md).
 *
 * Patches: 60 FPS, First person (R3 + D-pad Right), No Vignette, No depth of field, No Motion Blur, Skip intro logos, Weather fix.
 *
 * Send it BEFORE starting the game (needed for Skip intro logos). 1.6 stays running (until rest mode / power off):
 * at every GTA VI launch it reads settings.txt, checks the original 01.002.001 bytes of every line, writes each patch
 * only if all its lines match (cave code first, the jump into it last) and reads it back. A patch already in place is
 * left alone; anything else is skipped and logged. Sending it again only shows that another copy is running.
 * Log: /data/leonida-ee/payload.log
 *
 * 60 FPS here does not need 120 Hz forced: the game's own frame-rate setters are set to 60 (RVA 0x3f73e51, 0x40d2be1),
 * plus the frame-time floor fix. Research: HSgod's ps5-fpsunlocker-gta6 (offsets and how the cap works).
 * Code writes go through the game's page tables and the kernel direct map (code pages are not writable otherwise).
 *
 * FOV (1.6, group on by default): while the game runs and the FOV view cave is in it (payload group "FOV", or an
 * XML FOV / Ultrawide v0.4 entry) it reads /data/leonida-ee/fov.txt once a second: fov=<30..400> (third person,
 * percent of tan(FOV/2)); first person comes from the LEONIDA > Camera > First Person FOV row (fpfov_tick, 0 = Off =
 * game setting only; fov_fp in fov.txt is not read any more). A change is written live as two u32 values
 * (RVA 0xE7C7F80 / 0xE7C7F88), 4 bytes each.
 * The FOV cave (fov\fov.asm) uses the method of Kemerd / VIctory-NVIDIA-RT (GPL-3).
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
#include "label_text.h"    /* radio-wheel label match, shared with tests/test_label_text.c */
#include "patches.h"

#define VERSION   "1.2.0"
#define DIR_      "/data/leonida-ee"
#define TITLE     "PPSA38500"
#define LOCK_PORT 47991
#define FPS       60

typedef struct { char pad[45]; char msg[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);

static FILE *g_log;
/* Broken-down local time from the libc's localtime_r (Sony's localtime_s underneath). The struct is zeroed first and
   only trusted when the day got filled in, so it does not matter whether the call returns the pointer or 0, or leaves
   tm_gmtoff / tm_zone unset. Returns 0 when nothing came back. */
static int local_tm(time_t t, struct tm *tm) {
    memset(tm, 0, sizeof *tm);
    (void)localtime_r(&t, tm);
    return tm->tm_mday >= 1 && tm->tm_mday <= 31 && tm->tm_mon >= 0 && tm->tm_mon <= 11;
}
/* payload.log: one session per file, the previous one kept as payload.log.1 (main). Each line starts with the
   time from local_tm, to the millisecond, in the time zone named in the first line (the payload may only see UTC),
   so crashes and notes can be lined up with other logs. */
static void lg(const char *fmt, ...) {
    char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    if (g_log) {
        struct timeval tv; struct tm tm; char ts[32] = "";
        gettimeofday(&tv, NULL);
        time_t t = tv.tv_sec;
        if (local_tm(t, &tm)) strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);
        fprintf(g_log, "%s.%03d %s\n", ts, (int)(tv.tv_usec / 1000), b); fflush(g_log);
    }
    klog_printf("[leonida-ee] %s\n", b);
}
static void notify(const char *fmt, ...) {
    notify_t n; va_list ap; memset(&n, 0, sizeof n);
    strcpy(n.msg, "Leonida Enhanced: ");
    va_start(ap, fmt); vsnprintf(n.msg + strlen(n.msg), 2000, fmt, ap); va_end(ap);
    lg("NOTE %s", n.msg);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}

/* ------------------------------------------------------------ game process */
static int title_of(pid_t pid, char out[16]) {
    uint8_t info[0x100]; size_t i, k;
    memset(info, 0, sizeof info);
    if (sceKernelGetAppInfo(pid, info)) return -1;
    for (i = 0; i + 9 <= sizeof info; i++) {
        for (k = 0; k < 9; k++) {
            uint8_t c = info[i + k];
            if (k < 4 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9')) break;
        }
        if (k == 9) { memcpy(out, info + i, 9); out[9] = 0; return 0; }
    }
    return -1;
}
static int64_t now_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
static struct timeval g_gta_start;   /* find_gta: the kernel's start time (ki_start, wall clock) of the game it found */
static pid_t find_gta(void) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t sz = 0; uint8_t *buf, *p; pid_t found = -1; char tid[16];
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) || !(buf = malloc(sz))) return -1;
    if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
    for (p = buf; p < buf + sz;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (ki->ki_pid <= 0 || strncmp(ki->ki_comm, "eboot.bin", 9)) continue;
        if (!title_of(ki->ki_pid, tid) && !strcmp(tid, TITLE)) { found = ki->ki_pid; g_gta_start = ki->ki_start; break; }
    }
    free(buf);
    return found;
}
/* The game's age, from when its process started: now_ms() time of the start in g_gta_t0. A game this payload waited
   for was found within 20 ms of its start; one already running when the payload started is dated by the kernel
   (ki_start), so a payload loaded in the first seconds of a launch is not taken for a late one. */
static int64_t g_gta_t0;
static int g_found_running;   /* the game was already running when this payload started (late load or restart) */
static int64_t gta_age_ms(void) { return now_ms() - g_gta_t0; }
static void gta_dated(int running) {
    g_found_running = running;
    g_gta_t0 = now_ms();
    if (!running) return;
    struct timeval now; gettimeofday(&now, NULL);
    int64_t age = g_gta_start.tv_sec ? (int64_t)(now.tv_sec - g_gta_start.tv_sec) * 1000 + (now.tv_usec - g_gta_start.tv_usec) / 1000 : -1;
    if (age < 0) { g_gta_t0 -= 3600000; lg("GTA VI was already running (start time not readable: taken as long running)"); return; }
    g_gta_t0 -= age;
    lg("GTA VI was already running, for %lld ms", (long long)age);
}
/* GTA opens its screen about 1-2 s after it starts and mounts its save test slot at about 8 s (console test 1). A game
   older than this is past both. */
#define GTA_STARTED_MS 10000
#define GTA_SAVE_MOUNT_MS 6000   /* the Close game fix written later than this may come after the save test mount */
/* 1 while the game being patched was already running when this payload started (loaded after GTA, or restarted
   mid-game) and had passed its start-up (GTA_STARTED_MS): its code is loaded, and whatever it does at start (open the
   screen, mount saves) has happened */
static int g_late;
static uint64_t eboot_base(pid_t pid) {
    uint32_t h;
    if (kernel_dynlib_handle(pid, "eboot.bin", &h)) return 0;
    intptr_t b = kernel_dynlib_mapbase_addr(pid, h);
    return b > 0 ? (uint64_t)b : 0;
}

/* ------------------------------------------------------------ physical memory access (page walk + direct map) */
static uint64_t g_dmap, g_cr3;
static uint64_t proc_cr3(pid_t pid) {
    intptr_t proc = kernel_get_proc(pid);
    if (!proc || !KERNEL_OFFSET_VMSPACE_VM_PMAP) return 0;
    uint64_t vms = (uint64_t)kernel_getlong(proc + KERNEL_OFFSET_PROC_P_VMSPACE);
    uint64_t d[2];
    if (!vms || kernel_copyout((intptr_t)(vms + KERNEL_OFFSET_VMSPACE_VM_PMAP + 32), d, sizeof d)) return 0;
    g_dmap = d[0] - d[1];
    return d[1];
}
static uint64_t v2p(uint64_t va, uint64_t *lim) {
    uint64_t e = g_cr3 & 0x000ffffffffff000ull;
    for (int sh = 39; sh >= 12; sh -= 9) {
        e = (uint64_t)kernel_getlong((intptr_t)(g_dmap + e + ((va >> sh) & 0x1ff) * 8));
        if (!(e & 1)) return (uint64_t)-1;
        if ((e & 0x80) || sh == 12) {
            e &= (1ull << 52) - (1ull << sh);
            e |= va & ((1ull << sh) - 1);
            if (lim) *lim = (e | ((1ull << sh) - 1)) + 1;
            return e;
        }
        e &= 0x000ffffffffff000ull;
    }
    return (uint64_t)-1;
}
static int phys_rw(uint64_t va, void *buf, size_t len, int wr) {
    uint8_t *p = buf;
    while (len) {
        uint64_t lim = 0, pa = v2p(va, &lim);
        if (pa == (uint64_t)-1) return -1;
        size_t c = (size_t)(lim - pa); if (c > len) c = len;
        if (!c || lim <= pa) return -1;                       /* odd page entry: never loop forever */
        int r = wr ? kernel_copyin(p, (intptr_t)(g_dmap + pa), c) : kernel_copyout((intptr_t)(g_dmap + pa), p, c);
        if (r) return -1;
        va += c; p += c; len -= c;
    }
    return 0;
}

/* ------------------------------------------------------------ config: /data/leonida-ee/settings.txt */
#define CFG DIR_ "/settings.txt"
/* the comment lines at the top of settings.txt (also put in place of VI-Patch's when its file is taken over) */
static const char CFG_HEAD[] =
    "# Leonida Enhanced Edition " VERSION ": 1 = on, 0 = off. Edit over FTP; it is read again\n"
    "# every time GTA VI starts (the payload stays running until the console is turned off).\n"
    "# 1080p = render at 1080p instead of 1440p (use with 60 FPS for a steadier frame rate).\n"
    "# 40 FPS needs 120 Hz output (the 120 Hz switch does it); without it 40 FPS is left out.\n"
    "# Use 60 FPS OR 40 FPS, not both.\n"
    "# 120 Hz = the payload switches the video output to 120 Hz itself (no PS Patch System needed; the display must support it).\n"
    "# First person: R3 + D-pad Right. Freecam: R3 + D-pad Left.\n"
    "# Radio: L3 + D-pad Right/Left = next/previous song on Custom. In the wheel on Custom: R2 / L2 = next/previous song, L3 = next folder (subfolders of radio/).\n"
    "# Gyro aim: LEONIDA tab > Camera > Gyro Aim (hold L2 on foot, turn the controller); more in gyro.txt.\n"
    "# FOV: field of view from fov.txt (third person, fov=150), changed live while you play.\n"
    "# Radio: music in /data/leonida-ee/radio or in a radio folder on USB or extended storage plays on the Custom station of the radio wheel.\n"
    "# Color filter: Color Filter and Filter Strength rows in the LEONIDA tab (colorfilter.txt).\n"
    "# No criminal profile: crimes no longer lower your criminal profile; it stays at Professional.\n"
    "# Offline Store notice: Store in the pause menu shows the text of store.txt instead of the empty page and\n"
    "# the network error, and the Store dot is hidden. For offline play only.\n"
    "# Allow recording everywhere: the game never pauses PS5 recording or blocks screenshots (no \"blocked scene\").\n"
    "# Smooth steering: in a vehicle small stick movements steer more gently; full lock is unchanged (by Diner0l).\n"
    "# ATM cash steps: at an ATM the amount moves by $1 (D-pad), $100 (L1/R1) or $1,000 (L2/R2) per press (after HQ Cash Control).\n"
    "# Weather fix: the season follows the story; weather locks scripts leave behind are released after a save or an in-game day.\n"
    "# Rain fix: rain and shower weather (the seasons' rain days, Shower) shows clouds and rain again (payload only).\n"
    "# PSSR auto exposure: PS5 Pro with PSSR only, reduces the sky flashing when you drive fast.\n\n";
/* features VI-Patch had and Leonida Enhanced dropped: their lines stay in settings.txt and are ignored */
static const char *const DROPPED[] = { "No clothing", "Mandy replaces Lucia", "Vicky replaces Lucia", "Weather fix Classic",
                                       "Uncensored", "Gore dead bodies", "Explosion dismemberment" };
static int dropped_key(const char *k) {
    for (size_t i = 0; i < sizeof DROPPED / sizeof DROPPED[0]; i++) if (!strcasecmp(k, DROPPED[i])) return 1;
    return 0;
}
static int g_on[48];
_Static_assert(sizeof GROUPS / sizeof GROUPS[0] <= 48, "g_on, seen and st hold 48 groups");
static void load_config(int n) {
    static int logged_dropped;
    for (int i = 0; i < n; i++) g_on[i] = GROUPS[i].def;
    FILE *f = fopen(CFG, "r");
    if (!f) {
        f = fopen(CFG, "w");
        if (f) {
            fputs(CFG_HEAD, f);
            for (int i = 0; i < n; i++) fprintf(f, "%s=%d\n", GROUPS[i].name, GROUPS[i].def);
            fclose(f);
        }
        lg("no config: wrote defaults to " CFG);
        return;
    }
    char b[256]; int seen[48] = {0}, lastnl = 1;
    while (fgets(b, sizeof b, f)) {
        size_t bl = strlen(b); lastnl = bl && b[bl - 1] == '\n';
        char *eq = strchr(b, '=');
        if (b[0] == '#' || !eq) continue;
        *eq = 0;
        char *k = b, *e = eq - 1;
        while (*k == ' ' || *k == '\t') k++;
        while (e >= k && (*e == ' ' || *e == '\t')) *e-- = 0;
        int i;
        if (!strcasecmp(k, "No Dynamic Gradient")) k = "No Dark Edges";   /* old name from 1.6 test builds */
        if (dropped_key(k)) {                /* logged once per payload run, not at every game start */
            if (!logged_dropped) lg("config: '%s' is not part of Leonida Enhanced: ignored", k);
            continue;
        }
        for (i = 0; i < n; i++) if (!strcasecmp(k, GROUPS[i].name)) { g_on[i] = atoi(eq + 1) != 0; seen[i] = 1; break; }
        if (i == n) lg("config: unknown patch '%s'", k);
    }
    fclose(f);
    logged_dropped = 1;
    /* a newer payload has patches the file does not list yet: add them with their default */
    for (int i = 0; i < n; i++) {
        if (seen[i]) continue;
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
/* The LEONIDA tab's tables: read-only part (row records, strings, lists) in the zero tail of the read-only segment,
   and its menu objects in the bss tail. */
#define TAB_LO      0x9EC8EC0u
#define TAB_HI      0x9ECC000u
#define BSS_TAIL_LO 0xE7C54E8u   /* caves:ignore: bounds of the bss tail, compared against only */
#define BSS_TAIL_HI 0xE7C8000u   /* caves:ignore */
/* A tab line in the bss tail is one of the menu objects (104 B: list links, the game's item vtable, two pointers into
   our row records) or a pointer list of them. The game links them into its settings menu, so it may write their other
   fields once the tab is used. Such a line is ours when every 8-byte word that our bytes set to a pointer into our own
   areas (tab tables or bss tail) still holds it; another mod's data never carries those. Only for the tab group, whose
   lines are written with eboot base 0x400000 (patch_game refuses any other). */
static int tab_obj_ours(const struct pline *l, const uint8_t *cur, const uint8_t *nw) {
    if (l->rva < BSS_TAIL_LO || l->rva + l->n > BSS_TAIL_HI) return 0;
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
#define NOTRACK_SITE 0x1B482B0u
static const uint8_t RI_BLANK_JMP[7] = { 0xe9, 0x4b, 0xa1, 0xcb, 0x0c, 0x90, 0x90 };  /* site -> RI_BLANK */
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
                 (g->l == gCRG && l->rva == NOTRACK_SITE && l->n == 7 && !memcmp(cur, RI_BLANK_JMP, 7))) done++;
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
#define FOV_S    0xe7c7f80u     /* u32 percent, third person (0 = not set) */
#define FOV_SFP  0xe7c7f88u     /* u32 percent, first person */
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
static int fov_write(int t, int p) {               /* two u32 writes + read back; 0 = ok */
    uint32_t vt = (uint32_t)t, vp = (uint32_t)p, ct = 0, cp = 0;
    if (!g_cave) return -1;
    int r = phys_rw(g_base + FOV_S, &vt, 4, 1) | phys_rw(g_base + FOV_SFP, &vp, 4, 1);
    phys_rw(g_base + FOV_S, &ct, 4, 0); phys_rw(g_base + FOV_SFP, &cp, 4, 0);
    if (r || ct != vt || cp != vp) { lg("FOV: write FAILED (rc %d, read back %u/%u)", r, ct, cp); return -1; }
    g_mem_t = t; g_mem_p = p;
    return 0;
}

/* ------------------------------------------------------------ own memory block (src/caves.map zone "own")
   The eboot caves are full, so mods that only the payload installs live in a block mapped into the game right after
   the eboot image: RVA 0xE800000 (nothing is mapped from 0xE7C8000 to 0x10000000), in rel32 reach of every hook site,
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
#define OL_CAVE   0x8F69380u                  /* asm/ownload.asm (outside LPZ Framegen's 0x8F6A600..0x8F6BD31) */
#define OL_SITE   0x8412402u                  /* CPad::Update after scePadReadState (the Gyro aim site) */
#define OL_S      0xE7C5500u                  /* {u64 mmap, u32 req, u32 prot, u64 result} */
static const char OL_HEX[] = "5051b801000000b903000000f00fb10d74c185055958755b50515256574150415141524153554889e54883e4f0488d3d4c6c8905be000004008b154dc18505b9125000004983c8ff4531c9ff152fc1850548890538c18505c70526c18505020000004889ec5d415b415a415941585f5e5a595883bbb005000000e90a904aff";
static const uint8_t OL_ORIG[7] = { 0x83, 0xbb, 0xb0, 0x05, 0x00, 0x00, 0x00 };   /* cmp dword [rbx+0x5b0], 0 */
static int g_own;                             /* 1 = the block is in this game process */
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
static int own_gone(pid_t pid) {
    if (!g_own_gone && proc_cr3(pid) != g_cr3) { g_own_gone = 1; lg("Own block: the game closed or changed during the set-up: stopped"); }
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
    for (int i = 0; i < n; i++) if (cur[i] && cur[i] != cave[i]) { lg("Own block: loader cave %x not free", OL_CAVE); return OWN_NEVER; }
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
    g_own = 0; g_own_gone = 0;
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
            if (mk == OWN_MAGIC || used) {
                int mp = own_protect(pid, blk);   /* only a second hand here */
                if (own_gone(pid)) return OWN_LATER;
                lg("Own block: already in the game at %llx, %s (mprotect %d)", (unsigned long long)blk,
                   mk == OWN_MAGIC ? "exec test passed in an earlier run" : "an earlier run's mod runs from it", mp);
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
        memset(page, 0, sizeof page);
        for (uint64_t o = 0; o < OWN_SZ; o += sizeof page) wr |= kernel_proc_copyin(pid, page, (intptr_t)(blk + o), sizeof page);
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
    lg("Own block: exec test at %llx...", (unsigned long long)ta);
    int lr = own_load(pid, base, ta, 0, &tr);
    if (lr == OWN_LATER) return OWN_LATER;                   /* the stub did not run: nothing learned, again */
    if (lr || phys_rw(ta + 0x100, &cnt, 4, 0) || (uint32_t)tr != 0x56495032u || cnt != 1) {
        lg("Own block: exec test FAILED (rc %d, rax %llx, counter %u): mods in the block are off", lr, (unsigned long long)tr, cnt); return 0;
    }
    uint64_t mk = OWN_MAGIC;
    if (own_gone(pid)) return OWN_LATER;
    if (phys_rw(base + OWN_MARK, &mk, 8, 1)) lg("Own block: proof mark not written (a payload restart will test the block again)");
    lg("Own block: exec test OK (code in the block runs on the pad thread)");
    return g_own = 1;
}

/* Settings > Camera > LEONIDA > "Third Person Field of View" (our own menu row, group Unlock hidden settings):
   value v 0..74 -> 30 + 5*v percent (14 = 100 %). While the row is in the game it drives the FOV, fov.txt is ignored. */
static uint32_t g_own_last = 0xffffffffu;
/* The game does not keep this (PC) field on PS5: at every launch it comes back as the stock value 2.
   So the payload keeps the slider value in /data/leonida-ee/fovrow.txt and puts it back (14 = 100 % the first time). */
static uint32_t fovrow_saved(void) {
    FILE *m = fopen(DIR_ "/fovrow.txt", "r"); int s = 14;
    if (m) { if (fscanf(m, "%d", &s) != 1) s = 14; fclose(m); }
    return s < 0 || s > (int)OWN_FOV_MAX ? 14u : (uint32_t)s;
}
static void fovrow_save(uint32_t s) { FILE *m = fopen(DIR_ "/fovrow.txt", "w"); if (m) { fprintf(m, "%u\n", s); fclose(m); } }
__attribute__((unused)) static int ownrows_tick(void) {
    uint32_t w = 0, v = 0; uint64_t p = 0, obj = 0;
    if (!g_game || !g_cave) return 0;
    if (phys_rw(g_base + OWN_FOV_TITLE_RVA, &w, 4, 0) || w != OWN_FOV_TITLE) return 0;
    if (phys_rw(g_base + 0xE76F510u, &p, 8, 0) || !p || phys_rw(p + 8, &obj, 8, 0) || !obj) return 0;
    if (phys_rw(obj + OWN_FOV_FIELD, &v, 4, 0)) return 0;
    uint32_t s = fovrow_saved();
    if (v == 2 && s != 2) {                              /* stock value from the game: restore the player's value */
        if (!phys_rw(obj + OWN_FOV_FIELD, &s, 4, 1)) { v = s; if (g_own_last == 0xffffffffu) lg("FOV row: restored %u", s); }
    }
    if (v > OWN_FOV_MAX) return 0;
    if (v != g_own_last) {
        uint32_t pct = 30 + 5 * v;
        if (!phys_rw(g_base + FOV_S, &pct, 4, 1)) {
            if (g_own_last != 0xffffffffu) notify("FOV %u%%", pct);
            g_own_last = v; g_mem_t = (int)pct; lg("FOV: menu row %u -> third person %u%%", v, pct);
            if (v != s) fovrow_save(v);
        }
    }
    return 1;
}
#define RQ_WEATHER 0xE7C7F20u
#define RQ_TIME    0xE7C7F24u
#define RQ_SEASON  0xE7C7F28u
#define RQ_CYCLE   0xE7C7F2Cu
#define WFIX_KEY   0xE7C7F00u          /* Weather fix 3.3 state: key byte 0 = re-apply the chapter season next tick */
#define W_         0xD796A00u

static uint64_t settings_obj(void) {
    uint64_t p = 0, o = 0;
    if (phys_rw(g_base + 0xE76F510u, &p, 8, 0) || !p || phys_rw(p + 8, &o, 8, 0)) return 0;
    return o;
}
static int file_exists(const char *f) { FILE *x = fopen(f, "r"); if (x) fclose(x); return x != 0; }
static void file_touch(const char *f) { FILE *x = fopen(f, "w"); if (x) fclose(x); }
static int row_here(uint32_t rva, uint32_t key) { uint32_t w = 0; return !phys_rw(g_base + rva, &w, 4, 0) && w == key; }
static int vireq_here(void) {                                     /* site 0x151BF2C = e9 <rel32 to 0x8F69400> */
    uint8_t b[5] = {0}; int32_t rel = 0x8F69400 - (0x151BF2C + 5);
    return !phys_rw(g_base + 0x151BF2Cu, b, 5, 0) && b[0] == 0xE9 && !memcmp(b + 1, &rel, 4);
}
static void rq(uint32_t rva, uint32_t v) { phys_rw(g_base + rva, &v, 4, 1); }
/* first run: the donor fields hold stock values of other settings (0xC60 = 30, 0x854 = ?), so start at 0 once */
static uint32_t field_u32(uint64_t obj, uint32_t off, const char *init, uint32_t max) {
    uint32_t v = 0;
    if (!file_exists(init)) { phys_rw(obj + off, &v, 4, 1); file_touch(init); return 0; }
    phys_rw(obj + off, &v, 4, 0);
    if (v > max) { v = max; phys_rw(obj + off, &v, 4, 1); }   /* the slider has no upper limit of its own: snap it back */
    return v;
}

/* ---- Weather: 0 normal, 1..13 (see VIP_WEATHER_DESC) */
static const char *WXN[17] = { "am_sunny", "am_clear", "am_scattered_clouds", "am_clouds", "am_overcast", "am_haze",
    "am_misty", "am_fog", "am_drizzle", "am_shower", "am_rain", "am_heavyrain", "am_thunder_storm",
    "am_tropical_storm", "am_hurricane", "hail", "sandstorm" };
static const uint8_t WXI[17] = { 0x15, 0x13, 0x1a, 0x1b, 0x1f, 0x20, 0x16, 0x18, 0x28, 0x25, 0x24, 0x23, 0x2b, 0x2c, 0x2d, 0x0d, 0x0e };
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int wx_index(int v) {
    uint32_t n = 0, h = joaat_l(WXN[v - 1]), x = 0; uint64_t arr = 0;
    if (!phys_rw(g_base + W_, &n, 4, 0) && !phys_rw(g_base + W_ + 0x38, &arr, 8, 0) && arr && n && n < 1024)
        for (uint32_t i = 0; i < n; i++) if (!phys_rw(arr + (uint64_t)i * 0x38, &x, 4, 0) && x == h) return (int)i;
    return WXI[v - 1] < n ? WXI[v - 1] : -1;
}
static uint32_t g_wx_last = 0; static int64_t g_wx_next = 0;
/* The pin the Weather row asked for is noted in wxrow.pin with the game it was made in (pid and start time), so a
   payload restart in the same game knows the pin is the row's and not a script's (console test 2, F7: the restart
   cleared the row, the pin stayed, and setting the row to 0 released nothing). */
#define WXPIN DIR_ "/wxrow.pin"
static void wxpin_save(uint32_t v, int idx) {
    FILE *f = fopen(WXPIN, "w");
    if (f) { fprintf(f, "%d %lld %u %d\n", (int)g_pid, (long long)g_gta_start.tv_sec, v, idx); fclose(f); }
    else lg("Weather row: " WXPIN " not written (errno %d): a payload restart will clear the row", errno);
}
/* the row value of an earlier payload run in this game whose pin is still on (or still asked for), else 0 */
static uint32_t wxpin_ours(void) {
    FILE *f = fopen(WXPIN, "r"); int pid = 0, idx = -1; long long t = 0; unsigned v = 0;
    if (!f) return 0;
    int k = fscanf(f, "%d %lld %u %d", &pid, &t, &v, &idx); fclose(f);
    if (k != 4 || pid != (int)g_pid || !t || t != (long long)g_gta_start.tv_sec || !v || v > 17 || idx < 0 || idx != wx_index((int)v)) { unlink(WXPIN); return 0; }
    int32_t p = -1; uint32_t q = 0;
    if (phys_rw(g_base + W_ + 0x34C, &p, 4, 0) || phys_rw(g_base + RQ_WEATHER, &q, 4, 0)) return 0;
    if (p == idx || q == (uint32_t)idx + 1) return v;
    lg("Weather row: the earlier run's type %d is no longer pinned (pin %d): left to the game", idx, p);
    unlink(WXPIN);
    return 0;
}
static void wx_tick(uint64_t obj) {
    float f = 0;
    if (!row_here(WXROW_TITLE_RVA, WXROW_TITLE)) return;
    if (!file_exists(DIR_ "/wxrow.init")) { phys_rw(obj + WXROW_FIELD, &f, 4, 1); file_touch(DIR_ "/wxrow.init"); }
    if (phys_rw(obj + WXROW_FIELD, &f, 4, 0)) return;
    uint32_t v = f < 0.5f ? 0 : f > 16.5f ? 17 : (uint32_t)(f + 0.5f);
    if (v == 0) { if (g_wx_last) { rq(RQ_WEATHER, 0xFFFFFFFFu); unlink(WXPIN); lg("Weather row: released"); } g_wx_last = 0; return; }
    int idx = wx_index((int)v); if (idx < 0) return;
    int32_t p = -1; phys_rw(g_base + W_ + 0x34C, &p, 4, 0);
    if (v != g_wx_last || (p != idx && now_ms() >= g_wx_next)) {  /* new value, or a mission took it: ask again (max every 2 s) */
        rq(RQ_WEATHER, (uint32_t)idx + 1); g_wx_next = now_ms() + 2000;
        if (v != g_wx_last) { wxpin_save(v, idx); lg("Weather row: %u -> type %d (request)", v, idx); }
    }
    g_wx_last = v;
}

/* ---- Time of Day: 0 off, 1..24 = hour (24 = 00:00). Set once per change; the clock keeps running. */
static uint32_t g_td_last = 0;
static void td_tick(uint64_t obj) {
    if (!row_here(TDROW_TITLE_RVA, TDROW_TITLE)) return;
    uint32_t v = field_u32(obj, TDROW_FIELD, DIR_ "/tdrow.init", 24);
    if (v > 24) v = 24;
    if (v && v != g_td_last) { uint32_t h = v % 24; rq(RQ_TIME, h + 1); lg("Time row: %02u:00 (request)", h); }
    g_td_last = v;
}

/* ---- Season: 0 game (Weather fix), 1 winter, 2 spring, 3 summer, 4 autumn. Held: re-asked when the active pair differs. */
static const uint32_t SN_SET[4] = { 0x3EAC282Au, 0x6A4FDBC9u, 0x91F6D955u, 0x6C51F409u };
static const uint32_t SN_CYC[4] = { 0xD74C17E3u, 0x6F9D6D8Au, 0xE402EEEAu, 0xB0F34E0Cu };   /* chapter cycles (Weather fix table) */
static int season_active(uint32_t *set, uint32_t *cyc) {          /* sets[[0xD7970C8]].hash / .subs[[0xD7970CC]].hash */
    uint64_t sets = 0, subs = 0; uint32_t si = 0, ci = 0; uint16_t ns = 0, nc = 0;
    if (phys_rw(g_base + 0xD7970B8u, &sets, 8, 0) || !sets || phys_rw(g_base + 0xD7970C0u, &ns, 2, 0) ||
        phys_rw(g_base + 0xD7970C8u, &si, 4, 0) || phys_rw(g_base + 0xD7970CCu, &ci, 4, 0) || si >= ns) return 0;
    if (phys_rw(sets + si * 0x18ull, set, 4, 0) || phys_rw(sets + si * 0x18ull + 8, &subs, 8, 0) ||
        phys_rw(sets + si * 0x18ull + 0x10, &nc, 2, 0) || !subs || ci >= nc) return 0;
    return !phys_rw(subs + ci * 0x28ull, cyc, 4, 0);
}
static uint32_t g_sn_last = 0, g_sn_save_set = 0, g_sn_save_cyc = 0; static int64_t g_sn_next = 0;
__attribute__((unused)) static void sn_tick(uint64_t obj, int weatherfix_on) {
    if (!row_here(SNROW_TITLE_RVA, SNROW_TITLE)) return;
    uint32_t v = field_u32(obj, SNROW_FIELD, DIR_ "/snrow.init", 4), s = 0, c = 0;
    if (v > 4) v = 4;
    int have = season_active(&s, &c);
    if (v == 0) {
        if (g_sn_last) {                                            /* release */
            if (weatherfix_on) { uint8_t z = 0; phys_rw(g_base + WFIX_KEY, &z, 1, 1); lg("Season row: back to the Weather fix"); }
            else if (g_sn_save_set) { rq(RQ_CYCLE, g_sn_save_cyc); rq(RQ_SEASON, g_sn_save_set); lg("Season row: back to %08x/%08x", g_sn_save_set, g_sn_save_cyc); }
        }
        g_sn_last = 0; return;
    }
    if (!g_sn_last && have) { g_sn_save_set = s; g_sn_save_cyc = c; }   /* what to restore without the Weather fix */
    uint32_t ws = SN_SET[v - 1], wc = SN_CYC[v - 1];
    if (v != g_sn_last || (have && c != wc && now_ms() >= g_sn_next)) {
        rq(RQ_CYCLE, wc); rq(RQ_SEASON, ws); g_sn_next = now_ms() + 5000;   /* cycle first, set hash last (the trigger) */
        if (v != g_sn_last) lg("Season row: %u -> %08x/%08x (request)", v, ws, wc);
    }
    g_sn_last = v;
}

/* Weather / Time of Day are NOT kept between launches (user 2026-11-29). Their donor fields are real game settings the
   game saves itself, so at every launch: clear them, and for 2 minutes clear them again if the game's saved value comes back. */
static int64_t g_rows_t0; static uint32_t g_td0; static float g_wx0; static int g_rows_reset;
static void rows_reset(uint64_t obj) {
    int64_t t = now_ms(); uint32_t z = 0; float fz = 0, f = 0; uint32_t v = 0;
    if (!g_rows_reset) {
        g_rows_reset = 1; g_rows_t0 = t;
        if (row_here(TDROW_TITLE_RVA, TDROW_TITLE) && !phys_rw(obj + TDROW_FIELD, &g_td0, 4, 0) && g_td0) { phys_rw(obj + TDROW_FIELD, &z, 4, 1); lg("Time row: saved value %u cleared", g_td0); }
        uint32_t mine = row_here(WXROW_TITLE_RVA, WXROW_TITLE) ? wxpin_ours() : 0;
        if (mine) {   /* payload restarted mid-game and the row's pin is still on: the row keeps it (0 there = release) */
            g_wx_last = mine; g_wx_next = 0; g_wx0 = 0;
            lg("Weather row: %u from the earlier payload run is still pinned: kept", mine);
        } else if (row_here(WXROW_TITLE_RVA, WXROW_TITLE) && !phys_rw(obj + WXROW_FIELD, &g_wx0, 4, 0) && g_wx0 >= 0.5f) { phys_rw(obj + WXROW_FIELD, &fz, 4, 1); lg("Weather row: saved value cleared"); }
        return;
    }
    if (t - g_rows_t0 > 120000) return;
    if (g_td0 && row_here(TDROW_TITLE_RVA, TDROW_TITLE) && !phys_rw(obj + TDROW_FIELD, &v, 4, 0) && v == g_td0) phys_rw(obj + TDROW_FIELD, &z, 4, 1);
    if (g_wx0 >= 0.5f && row_here(WXROW_TITLE_RVA, WXROW_TITLE) && !phys_rw(obj + WXROW_FIELD, &f, 4, 0) && f == g_wx0) phys_rw(obj + WXROW_FIELD, &fz, 4, 1);
}
static void vip_rows_tick(int weatherfix_on) {
    uint64_t obj;
    if (!g_game || !vireq_here() || !(obj = settings_obj())) return;
    rows_reset(obj);
    wx_tick(obj); td_tick(obj); (void)weatherfix_on;   /* Season row removed (user 2026-11-29) */
}

static int code_is(uint32_t rva, const char *hex) {       /* bytes at rva == hex ? */
    uint8_t want[16], cur[16]; int n = (int)strlen(hex) / 2;
    hexb(hex, want, sizeof want);
    return n <= 16 && !phys_rw(g_base + rva, cur, n, 0) && !memcmp(cur, want, n);
}
/* ---- LEONIDA tab ON/OFF rows (own rows, OWNTAB.md W3): value byte in our bss, the game never saves it.
   First sight: the row shows the patch's current state (settings.txt). Then a change of the row switches the patch live,
   with live-safe writes: No Vignette = one byte per site (jne -> jno, same target), No Dark Edges = load addresses only. */
struct vtog { uint32_t title_rva; const char *key; uint32_t val_rva; const struct pline *l; int n; const struct pline *alt; int altn; const char *name; int cfg; };
static const struct vtog TOG[] = {
    { OWNTOG_TITLE_0, "vip_no_vignette",   OWNTOG_VAL_0, g3, 2, g3_xml, 2, "No Vignette", 0 },
    { OWNTOG_TITLE_1, "vip_no_dark_edges", OWNTOG_VAL_1, gD, 5, NULL, 0, "No Dark Edges", 0 },
    { OWNTOG_TITLE_2, "vip_no_dof",        OWNTOG_VAL_2, g4, 1, NULL, 0, "No depth of field", 0 },
    { OWNTOG_TITLE_3, "vip_no_lens_flare", OWNTOG_VAL_3, gL, 3, NULL, 0, "No lens flare", 0 },
    { OWNTOG_TITLE_7, "vip_no_motion_blur", OWNTOG_VAL_7, gMB, 2, NULL, 0, "No Motion Blur", 0 },
    { OWNTOG_TITLE_8, "vip_no_bloom",       OWNTOG_VAL_8, gNB, 2, NULL, 0, "No Bloom", 0 },
    { OWNTOG_TITLE_17, "vip_no_cam_shake",  OWNTOG_VAL_17, gCS, 3, NULL, 0, "No Camera Shake", 0 },
    { OWNTOG_TITLE_11, "vip_gyro",         OWNTOG_VAL_11, gGY + 1, 5, NULL, 0, "Gyro aim", 0 },   /* code + site only (constants: gy_tick) */
    { OWNTOG_TITLE_6, "vip_skip_logos",    OWNTOG_VAL_6, g5, 2, NULL, 0, "Skip intro logos", 1 },   /* start only: saved to settings.txt */
};
#define NTOG (int)(sizeof TOG / sizeof TOG[0])
static int g_tog_last[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static int lines_state(const struct pline *l, int n) { struct pgroup g = { "", 0, n, l }; return group_state(g_base, &g); }
static int lines_write(const struct pline *l, int n, int on) {
    static uint8_t b[2048], c[2048];             /* as apply_group: gyro code lines are 512 B (256 corrupted them) */
    for (int k = 0; k < n; k++) if (l[k].n > (int)sizeof b) return -1;   /* nothing written if a line can't fit */
    for (int k = 0; k < n; k++) {
        int i = on ? k : n - 1 - k;              /* on: caves/data first, jump last; off: jump back first */
        hexb(on ? l[i].new_ : l[i].orig, b, sizeof b);
        if (phys_rw(g_base + l[i].rva, b, l[i].n, 1) || phys_rw(g_base + l[i].rva, c, l[i].n, 0) || memcmp(b, c, l[i].n)) return -1;
    }
    return 0;
}
#include "webui_server.h"   /* web settings UI on port 1986 (needs GROUPS, g_on, CFG, lg) */
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int nocase_n(const char *a, const char *b, size_t n) {   /* no strncasecmp import on the PS5 */
    for (size_t i = 0; i < n; i++) { char x = a[i], y = b[i]; if (x >= 'A' && x <= 'Z') x |= 0x20; if (y >= 'A' && y <= 'Z') y |= 0x20; if (x != y || !x) return 0; }
    return 1;
}
/* rewrite one "name=v" line of settings.txt (the payload's own file; other lines are copied as they are) */
static int cfg_set_locked(const char *name, int v) {
    static char in[16384], out[17000]; size_t n = 0, o = 0; int found = 0;
    FILE *f = fopen(CFG, "r");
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
    if (!(f = fopen(CFG, "w"))) return -1;
    fwrite(out, 1, o, f); fclose(f);
    return 0;
}
static int cfg_set(const char *name, int v) {   /* the web UI thread writes settings.txt too */
    pthread_mutex_lock(&g_cfg_mu); int r = cfg_set_locked(name, v); pthread_mutex_unlock(&g_cfg_mu);
    return r;
}
/* No Bloom and No lens flare share gL's line 3 (0xa727e9, forces the modifier slot's apply path). It stays in while
   either of the two is on and goes back only when both are off. */
static int nb_force(int want) {
    const struct pline *f = &gL[2];
    int fst = lines_state(f, 1);
    if (want) return fst == S_DONE ? 0 : fst == S_ORIG ? lines_write(f, 1, 1) : -1;
    int keep = lines_state(gL, 2) == S_DONE || lines_state(gNB, 2) == S_DONE;   /* the other patch still on */
    return keep || fst == S_ORIG ? 0 : lines_write(f, 1, 0);
}
static void tog_tick(void) {
    for (int i = 0; i < NTOG; i++) {
        const struct vtog *t = &TOG[i];
        if (!row_here(t->title_rva, joaat_l(t->key))) { g_tog_last[i] = -1; continue; }
        if (g_own_pending && lines_in_own(t->l, t->n)) {          /* Gyro aim: its code goes in the own block, made first */
            if (g_tog_last[i] != -2) { lg("%s row: waits for the own memory block", t->name); g_tog_last[i] = -2; }   /* once per menu visit */
            continue;
        }
        if (t->cfg) {                                                          /* start-only patch: the row = settings.txt */
            int gi = cfg_index(t->name); if (gi < 0) continue;
            uint8_t v = 0;
            if (g_tog_last[i] < 0) { v = (uint8_t)g_on[gi]; phys_rw(g_base + t->val_rva, &v, 1, 1); g_tog_last[i] = g_on[gi]; continue; }
            if (phys_rw(g_base + t->val_rva, &v, 1, 0) || (v != 0) == g_tog_last[i]) continue;
            g_tog_last[i] = v != 0; g_on[gi] = v != 0;
            int r = cfg_set(t->name, v != 0);
            lg("%s row: %s from the next start%s", t->name, v ? "on" : "off", r ? " (settings.txt NOT written)" : "");
            if (!r) notify("%s %s (next start)", t->name, v ? "on" : "off");
            continue;
        }
        int st = lines_state(t->l, t->n), on = st == S_DONE;
        if (t->l == gL && st != S_DONE && lines_state(gL, 2) == S_ORIG) st = S_ORIG;          /* only the shared force line is in */
        if (t->alt && lines_state(t->alt, t->altn) == S_DONE) on = 1;          /* settings.txt form of the patch */
        uint8_t v = 0;
        if (g_tog_last[i] < 0) { v = (uint8_t)on; phys_rw(g_base + t->val_rva, &v, 1, 1); g_tog_last[i] = on; continue; }
        if (phys_rw(g_base + t->val_rva, &v, 1, 0)) continue;
        int want = v != 0;
        if (want == g_tog_last[i]) continue;
        g_tog_last[i] = want;
        if (want == on) continue;
        int r;
        if (want && t->l == gNB) r = st == S_ORIG ? (nb_force(1) || lines_write(t->l, t->n, 1)) : -1;   /* force line before the slot call */
        else if (want && t->l == gL) r = st == S_ORIG ? lines_write(gL, 2, 1) | nb_force(1) : -1;
        else if (want) r = st == S_ORIG ? lines_write(t->l, t->n, 1) : -1;
        else if (t->l == gNB && st == S_DONE) r = lines_write(t->l, t->n, 0) | nb_force(0);
        else if (t->l == gL && st == S_DONE) r = lines_write(gL, 2, 0) | nb_force(0);
        else if (st == S_DONE) r = lines_write(t->l, t->n, 0);
        else r = lines_write(t->alt, t->altn, 0);                             /* settings.txt form: back to the originals */
        lg("%s row: %s%s", t->name, want ? "on" : "off", r ? " (FAILED: bytes not as expected)" : "");
        if (!r) {
            notify("%s %s", t->name, want ? "on" : "off");
            int gi = cfg_index(t->name);                                         /* keep it for the next start too */
            if (gi >= 0 && g_on[gi] != want) { g_on[gi] = want; if (cfg_set(t->name, want)) lg("  settings.txt NOT written"); }
        }
    }
}
/* ---- Ultrawide row (0 off, 1 = 21:9, 2 = 32:9), switched live. The aspect is an immediate in the UW cave (two copies);
   the shared projection hook 0x196C03C is pointed at the UW cave or back at the FOV cave (rel32 only = live safe).
   Only the first switch-on of a session installs the cave (not running yet) and the 8-byte site 0xA7A30C. Off = 16:9 (neutral). */
#define UW_CAVE  0x8F6A220u
#define FOV_HOOK 0x8F6A2C1u
#define UW_SITE  0x196C03Cu
static const uint32_t UW_ASP[3] = { 0x3FE38E39u, 0x40155555u, 0x40638E39u };   /* 16:9, 21:9 (2.333), 32:9 (3.556) */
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
    g_uw_last = (int)v;
    if ((int)v == cur) return;
    int r = 0; uint32_t a = UW_ASP[v];
    if (v) {
        if (lines_state(&gW21[0], 1) == S_ORIG) r |= lines_write(&gW21[0], 1, 1);          /* cave (not running yet) */
        r |= phys_rw(g_base + UW_CAVE + 0x11, &a, 4, 1) | phys_rw(g_base + UW_CAVE + 0x3F, &a, 4, 1);
        if (lines_state(&gW21[2], 1) == S_ORIG) r |= lines_write(&gW21[2], 1, 1);          /* aspect site 0xA7A30C, once */
        if (!to_uw) {
            if (s[0] == 0xE9) { int32_t nr = rel5(UW_SITE, UW_CAVE); r |= phys_rw(g_base + UW_SITE + 1, &nr, 4, 1); }
            else r |= lines_write(&gW21[1], 1, 1);
        }
    } else {
        r |= phys_rw(g_base + UW_CAVE + 0x11, &a, 4, 1) | phys_rw(g_base + UW_CAVE + 0x3F, &a, 4, 1);   /* 16:9 = neutral */
        if (lines_state(gV, 2) == S_DONE) { int32_t nr = rel5(UW_SITE, FOV_HOOK); r |= phys_rw(g_base + UW_SITE + 1, &nr, 4, 1); }
        else r |= lines_write(&gW21[1], 1, 0);
    }
    static const char *UWN[3] = { "off", "21:9", "32:9" };
    lg("Ultrawide row: %s%s", UWN[v], r ? " (FAILED)" : "");
    if (!r) {
        notify("Ultrawide %s", UWN[v]);
        int i21 = cfg_index("Ultrawide 21:9"), i32 = cfg_index("Ultrawide 32:9");   /* keep it for the next start too */
        if (i21 >= 0 && g_on[i21] != (v == 1)) { g_on[i21] = v == 1; cfg_set("Ultrawide 21:9", v == 1); }
        if (i32 >= 0 && g_on[i32] != (v == 2)) { g_on[i32] = v == 2; cfg_set("Ultrawide 32:9", v == 2); }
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
#define GAME_FPFOV     0x8ECu          /* settings obj+0x8EC: game's MO_FPS_FOV (uint 0..20, default 13), read only, for the log */
#define GAME_FPFOV_VEH 0x8F0u          /* obj+0x8F0: MO_FPS_VEH_FOV (uint 0..20, default 10), read only */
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
    fpfov_log("set", v);
    if (v) notify("First person FOV %u%%", 30 + 5 * v); else notify("First person FOV off (game setting)");
}
/* ---- Offline Store notice (gSN, asm/store_notice.asm): the text of the game's network box after a Store selection.
   /data/leonida-ee/store.txt, UTF-8, one line per line (made with the default below when missing). store_tick writes it to
   ST_TEXT as one string with the game's line break "~n~" before the group goes in, and again whenever the file
   changes. At most ST_LINES lines of ST_LINE bytes, which always fit ST_TMAX (8 x 120 + 7 "~n~" = 981 B); longer
   lines are cut and lines past the limit dropped, both logged. The title is the game's own "Store" label. */
#define ST_FILE  DIR_ "/store.txt"
#define ST_COUNT 0xE8031C8u
#define ST_TEXT  0xE803200u
#define ST_TMAX  0x400u
#define ST_LINES 8
#define ST_LINE  120
_Static_assert(ST_LINES * ST_LINE + (ST_LINES - 1) * 3 < ST_TMAX, "store text limits must fit ST_TMAX");
static const char ST_DEFAULT[] =
    "The Store needs a PSN connection and is not available offline.\n"
    "You can change this text in /data/leonida-ee/store.txt.\n";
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
/* gSN's state for own_tick. The Store dot (gSN's only 1-byte line) may already be in place from the XML "No Store dot":
   the rest still original then counts as S_ORIG (apply_group writes the same byte again), not S_MIXED. */
static int sn_state(void) {
    int n = sizeof gSN / sizeof gSN[0], orig = 0, done = 0, dot_done = 0;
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
    if (!g_own || g_store_mtime < 0 || lines_state(gSN, sizeof gSN / sizeof gSN[0]) != S_DONE) return;
    struct stat st;
    int64_t mt = stat(ST_FILE, &st) ? 0 : (int64_t)st.st_mtime;
    if (mt != g_store_mtime) store_text_write();        /* edited (or removed: the default comes back) */
    uint32_t c;
    if (!phys_rw(g_base + ST_COUNT, &c, 4, 0) && c != g_store_count) { g_store_count = c; lg("Offline Store notice: shown (%u)", c); }
}
/* No Motion Blur: gMB only stops the settings loader, which ran at boot, so the two strength floats it wrote
   (3rd person, first person) are zeroed here while the patch is on and given back when it goes off. */
#define MB_STR 0xC62C408u
static float g_mb_save[2]; static int g_mb_saved, g_mb_on = -1;
static void mb_tick(void) {
    float f[2], z[2] = { 0.0f, 0.0f };
    int on = lines_state(gMB, 2) == S_DONE;
    if (phys_rw(g_base + MB_STR, f, 8, 0)) return;
    if (on && (f[0] != 0.0f || f[1] != 0.0f)) {
        if (!g_mb_saved) { memcpy(g_mb_save, f, 8); g_mb_saved = 1; }
        phys_rw(g_base + MB_STR, z, 8, 1);
    } else if (!on && g_mb_on == 1 && f[0] == 0.0f && f[1] == 0.0f) {
        float d[2] = { 0.2f, 0.2f };                         /* visualsettings default when nothing was saved */
        phys_rw(g_base + MB_STR, g_mb_saved ? g_mb_save : d, 8, 1);
        g_mb_saved = 0;
    }
    g_mb_on = on;
}
/* 120 Hz output without PS Patch System: the same method as PS Patch System (illusionyy, Apache-2.0,
   host/shellcode/user_videoout_120hz.cpp): sceVideoOutOpen is hooked, then IsOutputSupported / ConfigureOutput(handle, 15).
   Nothing else changes (like PS Patch System "120 Hz forced"). Freeze-at-launch + GOT slot route: HSgod's research. Late call (the system resets the output during startup,
   a later call sticks): timing idea from Swordpdf/ps5-mvfg (GPL-3.0), no code taken. */
#define HZ_GOT  0xA3EAA00u          /* GOT slot: sceVideoOutOpen */
#define HZ_CAVE 0x8F6BE00u
#define HZ_GOTRB 0xA3EAA28u         /* GOT slot: sceVideoOutRegisterBuffers2 */
#define HZ_GOTSF 0xA3EAAB8u         /* GOT slot: sceVideoOutSetFlipRate (its recalculation resets the output to 60 Hz) */
#define HZ_S    0xE7C7E80u          /* bss: real, isp, cfg (u64), stat, r1, r2, handle (u32) */
static int g_hz_state, g_pad_state, g_hz_arms; static int64_t g_hz_t0; static uint32_t g_hz_nre;
static const char *g_hz_off;   /* why 120 Hz cannot come on in this launch; NULL = it can (or not known yet) */
static const char HZ_LATE[] = "the payload started after GTA";   /* g_hz_off when the late load itself is the reason */
static char g_late_note[256];  /* patch_game: what a load after GTA's start costs this launch (one notification) */
static void late_note(const char *part) {
    size_t k = strlen(g_late_note);
    snprintf(g_late_note + k, sizeof g_late_note - k, "%s%s", k ? ", " : "", part);
}
static int hz_wanted(void) { int gi = cfg_index("120 Hz"); return gi >= 0 && g_on[gi]; }
/* called right after the game appeared, with the game stopped (SIGSTOP); resumes it briefly while libs load */
static void hz_install(pid_t pid) {
    uint64_t base = 0; uint32_t h = 0; intptr_t op = 0, isp = 0, cfg = 0, rb = 0, sf = 0; uint64_t slot = 0;
    for (int t = 0; t < 600; t++) {
        if (!base) base = eboot_base(pid);
        if (base && !g_cr3) g_cr3 = proc_cr3(pid);
        if (base && g_cr3 && !kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &h) && h) {
            op = kernel_dynlib_dlsym(pid, h, "sceVideoOutOpen");
            isp = kernel_dynlib_dlsym(pid, h, "sceVideoOutIsOutputSupported");
            cfg = kernel_dynlib_dlsym(pid, h, "sceVideoOutConfigureOutput");
            rb = kernel_dynlib_dlsym(pid, h, "sceVideoOutRegisterBuffers2");
            sf = kernel_dynlib_dlsym(pid, h, "sceVideoOutSetFlipRate");
            if (op && isp && cfg && !phys_rw(base + HZ_GOT, &slot, 8, 0) && slot) break;
        }
        kill(pid, SIGCONT); usleep(5000); kill(pid, SIGSTOP);
    }
    if (!base || !op || !isp || !cfg || !slot) { lg("120 Hz: libSceVideoOut not ready (base %llx open %llx slot %llx)", (unsigned long long)base, (unsigned long long)op, (unsigned long long)slot); return; }
    g_base = base;
    uint64_t cave = base + HZ_CAVE;
    if (slot == cave) {   /* an earlier run hooked this game (payload restart): its result says whether 120 Hz is on */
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
    uint64_t v[3] = { slot, (uint64_t)isp, (uint64_t)cfg }; uint32_t z[4] = { 0, 0, 0, 0 }; uint64_t chk = 0;
    int st = lines_state(gHZ, 1);
    if (st != S_ORIG && st != S_DONE) { lg("120 Hz: cave area not free (state %d)", st); return; }
    if ((st == S_ORIG && lines_write(gHZ, 1, 1)) || phys_rw(base + HZ_S, v, 24, 1) || phys_rw(base + HZ_S + 24, z, 16, 1)) { lg("120 Hz: cave/bss write failed"); return; }
    uint64_t zz[3] = { 0, 0, 0 }; phys_rw(base + HZ_S + 0x28, zz, 24, 1);      /* rb, sf, re-apply counters */
    /* the game resets the output to 60 Hz when it recalculates its flip rate: re-apply 120 Hz after these two calls */
    static const struct { uint32_t got, ent, bss; const char *nm; } RE[2] = { { HZ_GOTRB, 0x90, 0x28, "RegisterBuffers2" }, { HZ_GOTSF, 0xa0, 0x30, "SetFlipRate" } };
    intptr_t fn[2] = { rb, sf };
    for (int i = 0; i < 0; i++) {   /* re-apply hooks OFF: re-configuring after SetFlipRate/RegisterBuffers2 made RegisterBuffers2 fail (crash 0x851E0E2) */
        uint64_t sv = 0, ent = cave + RE[i].ent, real = (uint64_t)fn[i];
        if (!fn[i] || phys_rw(base + RE[i].got, &sv, 8, 0) || sv != real) { lg("120 Hz: %s slot %llx is not libSceVideoOut %llx: not hooked", RE[i].nm, (unsigned long long)sv, (unsigned long long)real); continue; }
        if (phys_rw(base + HZ_S + RE[i].bss, &real, 8, 1) || phys_rw(base + RE[i].got, &ent, 8, 1)) lg("120 Hz: %s hook write failed", RE[i].nm);
        else lg("120 Hz: %s hooked (120 Hz applied again after it)", RE[i].nm);
    }
    if (phys_rw(base + HZ_GOT, &cave, 8, 1) || phys_rw(base + HZ_GOT, &chk, 8, 0) || chk != cave) { lg("120 Hz: GOT write failed"); return; }
    if (g_found_running)   /* loaded in the first seconds of a launch: the hook's own report says whether it was in time */
        lg("120 Hz: Open hooked %lld ms after GTA started: 120 Hz comes on if the game had not opened its screen yet (the"
           " log says which within a minute) (open %llx isp %llx cfg %llx)", (long long)gta_age_ms(), (unsigned long long)op, (unsigned long long)isp, (unsigned long long)cfg);
    else lg("120 Hz: Open hooked at game start, before the game opened VideoOut (open %llx isp %llx cfg %llx)", (unsigned long long)op, (unsigned long long)isp, (unsigned long long)cfg);
}
/* 120 Hz + 60 FPS pacing (issue #111: flicker on a PS5 Pro): with frame lock auto the game shows each frame for
   60 / fps refreshes (0x44A326D, clamp 1..4; two more copies). Our 60 FPS sets fps = 60, so at 120 Hz that is 1 refresh
   and frames are shown for uneven times. Like HSgod's payload (ps5-fpsunlocker-gta6, built-in 120 Hz) the 60 / 61
   constants become 120 / 121 while 120 Hz is on: 120 / 60 = 2 refreshes = even 60 FPS. Only with 60 FPS (40 FPS uses its
   own fixed lock); never when 120 Hz did not come on (60 FPS would become 30). */
static const struct pline gHZK[] = {
    { 0x44A326E, 1, "3c", "78" }, { 0x44A3288, 1, "3d", "79" },
    { 0x851C81E, 1, "3c", "78" }, { 0x851C838, 1, "3d", "79" },
    { 0x852228C, 1, "3c", "78" }, { 0x85222A7, 1, "3d", "79" },
};
#define FRAMELOCK 0xE7BBB08u        /* u8 requested frame lock, 0xFF = auto: writing it makes the game redo SetFlipRate */
static void hz_pacing(void) {
    int g60 = cfg_index("60 FPS"), g40 = cfg_index("40 FPS");
    if (g60 < 0 || !g_on[g60] || (g40 >= 0 && g_on[g40])) { lg("120 Hz pacing: left stock (60 FPS not the active cap)"); return; }
    int st = lines_state(gHZK, 6);
    if (st != S_DONE) {
        if (st != S_ORIG) { lg("120 Hz pacing: SKIPPED (bytes not 01.002.001 originals)"); return; }
        if (lines_write(gHZK, 6, 1)) { lg("120 Hz pacing: write FAILED"); return; }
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
        if (!(r = apply_group(g_base, g))) {
            uint32_t us = 1000000 / 40; uint8_t lock = 3;   /* the frame time the game computed at 30; 3 vblanks = 40 */
            phys_rw(g_base + 0xe3be220, &us, 4, 1);
            phys_rw(g_base + FRAMELOCK, &lock, 1, 1);
        }
        kill(g_pid, SIGCONT);
    }
    if (!r) lg("40 FPS: applied (120 Hz is on: 3 refreshes per frame = 40)");
    else if (st != S_ORIG) lg("40 FPS: SKIPPED (bytes are not 01.002.001 originals, state %d)", st);
    else lg("40 FPS: SKIPPED (the game could not be stopped to write it, or a write FAILED)");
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
        if (phys_rw(g_base + HZ_S + 24, r, 16, 0) || phys_rw(g_base + HZ_S + 0x34, &nopen, 4, 0)) return;
        if (nopen != g_hz_nre) {
            g_hz_nre = nopen;
            lg("120 Hz: screen opened %u time(s); last handle 0x%x IsOutputSupported = 0x%x ConfigureOutput = 0x%x", nopen, r[3], r[1], r[2]);
        }
        return;
    }
    uint64_t slot = 0;
    if (g_hz_state == 0) {
        if (phys_rw(g_base + HZ_GOT, &slot, 8, 0) || slot != g_base + HZ_CAVE) {
            lg("120 Hz: not hooked this launch (send the payload before starting the game)");
            hz_failed("not hooked this launch"); return;
        }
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
#define FC_S     0xE7C7E00u
#define FCCFG    DIR_ "/freecam.txt"
struct fcst { uint32_t on, prev, npad, ncam, ncamon, supp; float yaw, pitch, pos[4], right[4], fwd[4], up[4], speed, look; uint32_t ntog; };
static int g_fc_init; static uint32_t g_fc_tog; static float g_fc_speed, g_fc_look;
static void fc_save(float speed, float look) {
    FILE *f = fopen(FCCFG, "w");
    if (!f) return;
    fprintf(f, "# Leonida Enhanced Freecam (R3 + D-pad Left). Left stick move, right stick look, R1 / L1 up / down,\n"
               "# R2 faster (x5), L2 slower (x0.1), D-pad Up / Down speed x2 / /2 (saved here).\n"
               "# speed = metres per second (0.25 to 128), look = turn speed in radians per second.\n"
               "speed=%.2f\nlook=%.2f\n", (double)speed, (double)look);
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
    if (!g_fc_init) {
        fc_read(&g_fc_speed, &g_fc_look);
        phys_rw(g_base + FC_S + offsetof(struct fcst, speed), &g_fc_speed, 4, 1);
        phys_rw(g_base + FC_S + offsetof(struct fcst, look), &g_fc_look, 4, 1);
        g_fc_init = 1; g_fc_tog = s.ntog;
        lg("Freecam: speed %.2f m/s, look %.2f rad/s", (double)g_fc_speed, (double)g_fc_look);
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
                         "D-pad Up / Down speed x2 / /2 (%.2g m/s)\nR3 + Left: back", (double)s.speed);
        else notify("Freecam off");
        lg("Freecam %s: hooks pad %u, camera %u (%u while on)", s.on ? "on" : "off", s.npad, s.ncam, s.ncamon);
    }
    if (s.speed > 0 && s.speed != g_fc_speed) {
        g_fc_speed = s.speed; fc_save(g_fc_speed, g_fc_look);
        lg("Freecam: speed %.2f m/s (saved)", (double)g_fc_speed);
    }
}
#define GY_S     0xE800900u     /* own memory block (OWN_RVA) */
#define GYCFG    DIR_ "/gyro.txt"
#define GYROWS   DIR_ "/gyrorows.txt"
#define GY_RO    0xE800800u     /* gyro constants (own memory block) */
/* Gyro aim v7 (GYRO-AIM.md): the cave turns the active game camera directly (method: Gyro4All by gfgerard, MIT).
   Settings in the cave's state S (runs/gyroaim/gyro.c struct S): +0x20 mode, sens_yaw, sens_pitch, dz, smooth,
   +0x4C local (0 = player space), +0xBC tpoff, fpoff. Written every second (the game clears this bss once after start).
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
    int rows = gyrows_tick();
    const struct pgroup *g = NULL;
    for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (GROUPS[i].l == gGY) g = &GROUPS[i];
    if (!g) return;
    for (int i = 0; i < g->n; i++) {          /* code + site in place? (the bss constants are checked below) */
        struct pgroup one = { g->name, 0, 1, &g->l[i] };
        if (g->l[i].rva != GY_RO && group_state(g_base, &one) != S_DONE) return;
    }
    for (int i = 0; i < g->n; i++) {          /* the game clears this bss after start: put the constants back */
        struct pgroup one = { g->name, 0, 1, &g->l[i] };
        if (g->l[i].rva == GY_RO && group_state(g_base, &one) != S_DONE && !apply_group(g_base, &one))
            lg("Gyro aim: constants written again (the game had cleared them)");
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
/* ---- Radio (RADIO-SYSTEM.md sections 6-8, design v2: no skip cave, no silent mode).
   vi-radio.elf (player) and radiocustom.elf (Custom station "add") are built in byte-identical and started as their own
   processes through the loader on 127.0.0.1:9021. Patch group "Custom radio" = the retune gate bypass (gate.asm): the
   clone is tuned without a physical slot, so the game plays it silent. Driver (main thread only):
   once the radio list is stable -> radiocustom "add"; when custom.log shows the station added:
   D1 clone +0x624 = -1 (add copies the template's slot), D5 UI table entry for 0xF60CF1EA (name + icon = the template's),
   then D3 every 250 ms: in a vehicle, its radio on and tuned to Custom -> player resume, else pause. */
#include "vi_radio_elf.h"
#include "radiocustom_elf.h"
#define RADIO_DIR DIR_ "/radio"
#define RC_LOG    RADIO_DIR "/custom.log"
#define RC_CLONE  0xE7C6000u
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
/* Radio Volume row (LEONIDA > Experimental, row 10): 0..10 = 0..100 % of the player's own stream (vi-radio.elf "vol N",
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
static void player_start(void) {
    if (!radio_wanted()) { lg("Radio: Custom radio is off (settings.txt Custom radio=0): player not started"); return; }
    mkdir(RADIO_DIR, 0777);
    if (player_running()) { lg("Radio: player already running"); return; }
    if (!music_present()) { lg("Radio: no music in " RADIO_DIR " or USB:/radio, player not started"); return; }
    radio_txt_volume((int)radvol_saved() * 10);
    to_loader(vi_radio_elf, vi_radio_elf_len, "vi-radio.elf (player, starts Off)");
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
static int rc_rd(uint64_t a, void *v, size_t n) { return kernel_proc_copyout(g_pid, (intptr_t)a, v, n); }
static int rc_wr(uint64_t a, const void *v, size_t n) {
    uint8_t chk[0x18];
    if (kernel_proc_copyin(g_pid, (void *)v, (intptr_t)a, n)) return -1;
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
   payload names cave: site 0x1F6B340 e93b050007909090 -> e9bb020007909090. When the wheel asks key 0xFD094486, the cave
   runs the original lookup and stores the object ptr (0xE7C7180), a hit count (0xE7C7188) and a copy (0xE7C7190).
   v2: the cave itself writes "Custom\0" into that object's string right away (same checks: vtable VA 0xA7B7D20, >= 7
   chars; counter 0xE7C718C), so the first wheel view already reads "Custom". rc_fast (250 ms) then re-checks (or writes
   it if the cave did not) and puts the site back to the payload names jump. Other keys go to the names cave as before. */
#define CAP_CAVE  0xE802300u     /* own memory block (was 0x8F6B600) */
#define CAP_RES   0xE7C7180u
#define CAP_SITE  0x1F6B340u
static const char CAP_HEX[] = "81fe864409fd7405e9739576fa4883ec08e8900000004883c408ff05684efcff488905594efcff4885c07479515231c9488b140850488d05544efcff488914085883c10883f93072e7488b1031c950488b040a52488d15654efcff4889040a5a5883c10883f94072e5488d0db059bbfb483908752e488b50084885d2742531c9803c0a00741dffc183f90772f3c7024375737466c742046f6dc6420600ff05e94dfcff5a59c3554889e541574156e9958f76f3";
static const uint8_t CAP_SITE_PAY[8] = { 0xe9, 0x3b, 0x05, 0x00, 0x07, 0x90, 0x90, 0x90 };   /* payload names jump */
static const uint8_t CAP_SITE_NEW[8] = { 0xe9, 0xbb, 0x6f, 0x89, 0x0c, 0x90, 0x90, 0x90 };   /* site -> CAP_CAVE */
static int g_rc_cap;                          /* 0 off, 1 waiting for the wheel, 2 done */
static int rc_cap_reuse(void);
static void rc_cap_install(void) {
    uint8_t site[8], cave[179], cur[179];
    if (rc_cap_reuse()) return;
    hexb(CAP_HEX, cave, sizeof cave);
    if (phys_rw(g_base + CAP_SITE, site, 8, 0) || memcmp(site, CAP_SITE_PAY, 8)) { lg("Radio: names site is not the payload names jump: name capture skipped"); return; }
    if (phys_rw(g_base + CAP_CAVE, cur, sizeof cur, 0)) { lg("Radio: capture cave area unreadable: name capture skipped"); return; }
    for (size_t i = 0; i < sizeof cur; i++) if (cur[i] && cur[i] != cave[i]) { lg("Radio: capture cave area 0x%x not free: name capture skipped", CAP_CAVE); return; }
    static const uint8_t z[0x80];
    if (phys_rw(g_base + CAP_RES, (void *)z, sizeof z, 1) || phys_rw(g_base + CAP_CAVE, cave, sizeof cave, 1) ||
        phys_rw(g_base + CAP_SITE, (void *)CAP_SITE_NEW, 8, 1)) { lg("Radio: capture install write failed"); phys_rw(g_base + CAP_SITE, (void *)CAP_SITE_PAY, 8, 1); return; }
    g_rc_cap = 1;
    lg("Radio: name capture in (site 0x%x -> 0x%x): waiting for the wheel to ask key fd094486", CAP_SITE, CAP_CAVE);
}
static void rc_cap_poll(void) {
    if (g_rc_cap != 1) return;
    uint32_t hits = 0; uint64_t obj = 0;
    if (phys_rw(g_base + CAP_RES + 8, &hits, 4, 0) || !hits) return;
    phys_rw(g_base + CAP_RES, &obj, 8, 0);
    phys_rw(g_base + CAP_SITE, (void *)CAP_SITE_PAY, 8, 1);   /* site back to the payload names jump first */
    g_rc_cap = 2;
    uint64_t vt = 0, str = 0; char old[64] = {0};
    if (!obj || rc_rd(obj, &vt, 8) || rc_rd(obj + 8, &str, 8) || !str || rc_rd(str, old, sizeof old - 1)) {
        lg("Radio: name capture: object %llx unreadable (hits %u), site restored", (unsigned long long)obj, hits); return;
    }
    size_t n = strnlen(old, sizeof old - 1);
    lg("Radio: name capture: object %llx vtable %llx string %llx \"%s\" (hits %u), site restored", (unsigned long long)obj,
       (unsigned long long)vt, (unsigned long long)str, old, hits);
    if (vt != g_base + 0xA7B7D20u - 0x400000u) { lg("Radio: name capture: not the expected text class: not written"); return; }
    if (!strncmp(old, "Custom", 7)) { lg("Radio: name text already \"Custom\""); return; }
    if (n < 7) { lg("Radio: name text too short (%u): not written", (unsigned)n); return; }
    static const char nw[7] = { 'C', 'u', 's', 't', 'o', 'm', 0 };
    lg("Radio: name text -> \"Custom\" rc %d", rc_wr(str, nw, 7));
}
/* after "Custom station added" in custom.log: D1 + D5 */
static void rc_after_add(const char *part) {
    uint64_t obj = 0; rc_rd(g_base + 0xDCEC6C0u, &obj, 8);
    uint32_t tpl_hash = 0; const char *p = strstr(part, "name hash ");   /* "template list[i] .. (N bytes, name hash xxxxxxxx)" */
    if (p) tpl_hash = (uint32_t)strtoul(p + 10, NULL, 16);
    uint32_t m1 = 0xFFFFFFFFu, was = 0;
    phys_rw(g_base + RC_CLONE + 0x624, &was, 4, 0);
    int r = phys_rw(g_base + RC_CLONE + 0x624, &m1, 4, 1);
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
    {   /* every 30 s: the Custom radio guards (D4 random pick 0xE7C6F3C, next-skip 0xE7C6F50) */
        static int64_t next;
        if (now_ms() >= next) {
            uint32_t r = 0, n = 0;
            if (g_game && next && !phys_rw(g_base + 0xE7C6F3Cu, &r, 4, 0) && !phys_rw(g_base + 0xE7C6F50u, &n, 4, 0))
                lg("Radio: guards: random pick %u, next-skip %u", r, n);
            next = now_ms() + 30000;
        }
    }
    if (g_own_pending) return;               /* its caves live in the own memory block: made first */
    if (!g_own) { if (g_rc_state >= 0) { lg("Radio: own memory block not in the game: Custom radio off this game"); g_rc_state = -1; } return; }
    if (g_rc_state < 0) return;
    uint64_t obj = 0; uint32_t count = 0, wheel = 0; uint64_t ped = 0;
    rc_rd(g_base + 0xDCEC6C0u, &obj, 8);
    if (obj) { rc_rd(obj + 0x840, &count, 4); rc_rd(obj + 0x964, &wheel, 4); }
    if (g_rc_state == 2) {                   /* re-run when the radio list was rebuilt without Custom */
        if (ri_wanted()) { ri_keep_listed(obj, count, wheel); return; }
        static uint64_t list[256]; int found = 0;
        if (obj && count >= 1 && count <= 255 && !rc_rd(obj + 0x40, list, 8ull * count))
            for (uint32_t i = 0; i < count; i++) if (list[i] == g_base + RC_CLONE) { found = 1; break; }
        if (!found && obj && count == 141 && wheel == 22) { lg("Radio: radio list rebuilt without Custom: setting it up again"); g_rc_state = 0; g_rc_stable = 0; }
        return;
    }
    if (g_rc_state == 0) {                   /* wait: radio list built and stable for 10 s (read only) */
        {   /* hot swap: the payload attached to a game that already has Custom in its list -> no re-add */
            static uint64_t list[256]; int found = 0;
            if (obj && count >= 1 && count <= 255 && !rc_rd(obj + 0x40, list, 8ull * count))
                for (uint32_t i = 0; i < count; i++) if (list[i] == g_base + RC_CLONE) { found = 1; break; }
            if (found) {
                lg("Radio: Custom already in the station list (count %u, wheel %u): no add, name capture + player control", count, wheel);
                rc_ui_entry(obj, 0); rc_cap_install();
                g_rc_state = 2; g_rc_play = 0;
                return;
            }
        }
        rc_rd(g_base + 0xDCDBCB0u, &ped, 8);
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
        if (!music_present()) { lg("Radio: no music, Custom station not added"); g_rc_state = -1; return; }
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
            if (++g_ri_tries < RI_TRIES) lg(ru == -1 ? "Radio inject: setup %d of %d failed (count %u, wheel %u): Custom not in the list, waiting until the list changes"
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
   song. Pad 0 = eboot + 0xE063630, held bits u32 +0x30: L3 0x200, Right 0x2000, Left 0x8000 (GYRO.md, console-verified).
   Polled every 50 ms by game_loop while playing; acts on the press edge. Read only. */
#define PAD0_HELD 0xE063660u
static uint32_t g_pad_last;
/* R2 / L2 with the radio wheel open on Custom = next / previous song (the wheel's own L1 / R1 change station). From
   lowbit's viradio (PR #122, live-checked there): pad held R2 0x2, L2 0x1. Radio wheel open (issue #139, by lowbit, PR #174:
   the weapon wheel and slow-motion abilities set the same slow time bit 0x04 of 0xADB71AC, so R2 / L2 / L3 acted there
   too): bit 0x04 AND the radio wheel's own station callback is registered on the radio (radio_wheel_open, below). Custom
   highlighted: the wheel's newest entry is Custom's (wheel_custom_entry, below); radio on (+0x1008 == 1) with a playing
   emitter (+0xF90), game not paused (0xADB71AD == 0). Not asked here: that the radio is tuned to Custom ([radio+0xF68]):
   in a passenger seat that pointer is not Custom while Custom is highlighted and plays (#277, ShuaBlue's console
   trace), so R2 / L2 did nothing there. Only the live label's station hop (live_label=1) still asks for it.
   Press edge only; R2 / L2 (gas / brake in cars) do nothing outside that. Game-audio Custom only. */
#define RVA_TIMEFLAGS 0xADB71ACu
/* Radio wheel open (lowbit, PR #174, console 2026-12-04). Scripts register station callbacks on the radio with native
   0x6ACC3C0: radio object +0xD78 is their list (+0x10 u32 capacity, +0x14 u32 count, +0x18 entries), an entry is
   {vtable, +0x8 i32 kind (1), +0xC u32 script thread, +0x10 u32 function handle, +0x14 i32 registration id}. The radio
   wheel's script registers its callback in the frame the wheel opens and removes it in the frame it closes (all tabs,
   cars and on foot); none in the weapon wheel, the phone, the pause menu or the map. The entry must be the wheel's: its
   function handle (0x80000000 | heap << 28 | index << 4 | type, resolved like the game's 0x45A2A70: the heap's context is
   one of the three at 0xABC28B8 with +0x17E8 == heap, its handle table of that type {u64 base, u32 capacity, u32 stride}
   at +0x15A8 + type * 0x40, the slot's low 56 bits point to the object) names a script delegate: +0x8 type descriptor
   0xA2AD150, +0x10 0, +0x18 u32 function reference = 0x0010A92E for the radio wheel. The registration id is remembered
   while the wheel stays open. Read only; any read that fails or does not fit = not the radio wheel. */
#define RO_CALLBACKS  0xD88u                  /* radio object: station callback list, {u32 capacity, u32 count, u64 entries} */
#define RW_CB_VT      0xA2EE5A8u              /* vtable of a callback entry */
#define RW_CB_FN      0x0010A92Eu             /* function reference of the radio wheel script's station callback */
#define SCR_HEAPS     0xABC28B8u              /* the three script heap contexts */
#define SCR_DELEGATE  0xA2AD150u              /* type descriptor of a script delegate */
static uint32_t g_rw_cb;                      /* registration id of the radio wheel's callback while it is open; 0 = closed */
static int g_rw_seen;                         /* the wheel was open at a poll since ri_watch_leave last looked */
static int64_t g_rw_mm_since;                 /* Custom highlighted, radio tuned elsewhere: since when (0 = not now) */
static int g_rw_note;                         /* log lines written this game: 1 = wheel found, 2 = another script's callback,
                                                 4 = Custom highlighted with the radio tuned elsewhere (passenger) */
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
        if (!(g_rw_note & 2)) { g_rw_note |= 2; lg("Radio: station callback %u is not the radio wheel's (function %08x, handle %08x): left out", e.id, fn, e.fn); }
    }
    return 0;
}
static uint64_t g_ri_st;                      /* the unlocked Custom station (radio inject, set in ri_unlock) */
static int g_rw_entry = -1;                   /* the radio wheel's highlighted entry; -1 = wheel closed / not known yet */
static int wheel_custom_entry(void);
static int wheel_on_custom(int need_tuned) {   /* need_tuned: [radio+0xF68] must be Custom too (live label hop only) */
    uint8_t tf[2] = {0}, on = 0; uint64_t ro = 0, cur = 0, em = 0;
    if (!g_ri_st || rc_rd(g_base + RVA_TIMEFLAGS, tf, 2) || !(tf[0] & 0x04) || tf[1] || rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro ||
        !radio_wheel_open(ro)) { g_rw_entry = -1; g_rw_cb = 0; g_rw_mm_since = 0; return 0; }
    g_rw_seen = 1;
    int hl = wheel_custom_entry();            /* every poll while open: it follows the wheel's events */
    if (rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0xF90, &em, 8) || rc_rd(ro + 0x1008, &on, 1)) return 0;
    if (!hl || on != 1 || !em) { g_rw_mm_since = 0; return 0; }
    /* the passenger-seat note: only when the mismatch holds for 150 ms, so a driver scrolling past Custom (the wheel
       retunes a moment after the highlight moves) does not use up the once-per-game line */
    if (cur == g_ri_st) g_rw_mm_since = 0;
    else if (!g_rw_mm_since) g_rw_mm_since = now_ms();
    else if (now_ms() - g_rw_mm_since >= 150 && !(g_rw_note & 4)) {
        uint64_t veh = 0; rc_rd(ro + 0xF98, &veh, 8);
        g_rw_note |= 4;
        lg("Radio: wheel on Custom with the radio tuned to %llx for 150 ms (vehicle %llx; passenger seat?): R2 / L2 still skip",
           (unsigned long long)cur, (unsigned long long)veh);
    }
    return !need_tuned || cur == g_ri_st;
}
/* folders in Custom (issues #131 / #149): state shared by rc_pad and the icon code below */
#define FIC_MAX 16
static int g_fic_n = 1, g_fic_i, g_fic_songs[FIC_MAX], g_fic_cover[FIC_MAX], g_fold, g_ip_pinned, g_ip_px;  /* g_ip_px: folder whose pixels the picture holds */
static uint64_t g_fic_img[FIC_MAX], g_fic_tex[FIC_MAX], g_fic_ui[FIC_MAX];   /* image, grcTexture, UI texture per folder */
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
   player. Cave runs/radioinject/ri.c (591 B at RI_CAVE) = slot 0 of the wave player vtable (RVA 0xA395598, original
   GenerateFrame 0x6049F0). State bss 0xE7C6E00 (struct RS in ri.c): +0 game malloc, +0x18 target station sound id,
   +0x20 gain, +0x2C "IRAD". The player (vi-radio.elf, inject mode) fills the ring the cave allocates.
   T1 (console-proven 2026-12-01): any car station. T2: Custom = the real hidden station 0xFD094486 ("Thrillbilly", list
   index 40) unlocked onto the wheel (asset +0x1 flags &= ~0x30, asset +0xC order = last, radio +0x978 = 1 list changed);
   target = its sound id (station +0x8, 52 live). No radiocustom clone in this mode. */
#include "ri_cave.h"
#define RI_CAVE  0xE802800u     /* own memory block (was 0x8F6B9A0) */
#define RI_ST    0xE7C6E00u
#define RI_BLANK_ST 0xE7C6E78u   /* station word of the blank and stay caves (ri_song keeps it) */
#define RI_VT    0xA395598u
#define RI_GENF  0x6049F0u
#define RI_MAGIC 0x44415249u
static int g_ri;                              /* 0 not yet, 1 installed, -1 off / failed (this game) */
static int g_ri_stay;                         /* stay cave (ri_stay): 0 not yet, 1 in, -1 off (this game) */
static uint64_t g_ri_malloc;
static uint32_t g_ri_target = 0xFFFF;
static uint64_t g_ri_st;                      /* the unlocked hidden station (T2) */
static uint32_t g_ri_ord, g_ri_fx;            /* asset +0xC order and +0x2C effect as ri_unlock left them */
static uint64_t g_ri_iconkey;                 /* Custom's wheel icon key (the donor's), 0 = none */
#define RI_HASH 0xFD094486u
#define RI_HIDDEN_LOCKED 0x3Cu                    /* station asset flags: field 2 hidden (0x30), field 1 locked (0x0C) */
#define RI_ICON_DONOR 0x914C61B6u                 /* hidden station whose wheel icon Custom borrows (lowbit's choice) */
#define RI_FX_REF 0x0020283Cu                     /* the hidden station's effect reference (asset +0x2C), 01.002.001 */
static int ri_wanted(void) { return access(RADIO_DIR "/tv.txt", F_OK) != 0; }   /* default; tv.txt = old ShellUI TV path */
/* T2: unlock the hidden station onto the wheel; UI entry icon key cleared (empty box), name via the capture ("Custom").
   0 = done (g_ri_st set), -1 = the whole list read and the hidden station not in it, -2 = the list or an entry of it
   unreadable (not found, but it may be the unread entry). */
static int ri_unlock(uint64_t obj) {
    static uint64_t list[256]; uint32_t count = 0, wheel = 0;
    rc_rd(obj + 0x840, &count, 4); rc_rd(obj + 0x964, &wheel, 4);
    if (!count || count > 256 || rc_rd(obj + 0x40, list, 8ull * count)) { lg("Radio inject: station list unreadable"); return -2; }
    uint32_t maxo = 0, skipped = 0; uint64_t st = 0, as = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t a = 0; uint32_t h = 0, o = 0;
        if (!list[i] || rc_rd(list[i] + 0x368, &a, 8) || !a || rc_rd(a + 8, &h, 4)) { skipped++; continue; }
        if (i < wheel && h != RI_HASH && !rc_rd(a + 0xC, &o, 4) && o > maxo && o < 1000000) maxo = o;
        if (h == RI_HASH) { st = list[i]; as = a; lg("Radio inject: hidden station %08x at index %u (%s), station %llx asset %llx", h, i,
                                                     i < wheel ? "on the wheel" : "hidden", (unsigned long long)st, (unsigned long long)as); }
    }
    if (!st && skipped) { lg("Radio inject: station %08x not found, %u of %u entries unreadable", RI_HASH, skipped, count); return -2; }
    if (!st) { lg("Radio inject: station %08x not in the list", RI_HASH); return -1; }
    uint32_t fl = 0, ord = 0; rc_rd(as + 1, &fl, 4); rc_rd(as + 0xC, &ord, 4);
    uint32_t nfl = fl & ~RI_HIDDEN_LOCKED, nord = maxo + 1000; uint8_t one = 1;
    int r = 0;
    if (nfl != fl) r |= rc_wr(as + 1, &nfl, 4);
    if (ord <= maxo) r |= rc_wr(as + 0xC, &nord, 4); else nord = ord;
    r |= rc_wr(obj + 0x978, &one, 1);
    lg("Radio inject: unlock flags %08x -> %08x, order %u -> %u (wheel max %u), list changed rc %d", fl, nfl, ord, nord, maxo, r);
    g_ri_ord = nord;
    /* Stereo (issue #160, by lowbit, PR #172): the station's settings name an effect (asset +0x2C; 139 of the 141 stations
       have none) that the game puts on the station's stereo submix each time the radio starts it, and that effect plays its
       left input on both sides: our right channel was lost after the wave player. No effect = stereo, like any game
       station. Only the known reference is cleared; anything else is left as it is. */
    uint32_t fx = 0, nofx = 0xFFFFFFFFu;
    if (rc_rd(as + 0x2C, &fx, 4)) lg("Radio inject: station effect unreadable: left alone (Custom stays mono)");
    else if (fx == RI_FX_REF) lg("Radio inject: station effect %08x -> none (stereo) rc %d", fx, rc_wr(as + 0x2C, &nofx, 4));
    else if (fx != nofx) lg("Radio inject: station effect %08x is not the known one: left alone", fx);
    g_ri_fx = fx == RI_FX_REF ? nofx : fx;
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
   (0x669F280: stations neither locked, flags & 0xC == 4, nor hidden, flags & 0x30 == 0x10). Its lock native 0x6ACCA10
   with the "random station" hash 0xEBE23568 picks rng % wheel count and can lock Custom, and a locked or hidden Custom
   leaves the wheel. The old check (state 2 below) looked for the clone, never there in inject mode, so it fired on any
   wheel of 22 (also when another station was locked: noise), never undid a lock on Custom (ri_unlock cleared only the
   hidden field), and missed a real rebuild of the station objects (0x44D0EF0 frees them; the wheel stays 23 since the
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
        /* the address may already hold another station (0x44D0EF0 frees all stations, the rebuild allocates them
           again): the stay and blank caves' station word and the inject cave's sound id must not point at it during
           the re-setup (ri_song and ri_tick do not run until Custom is back) */
        uint64_t no_st = 0;
        g_ri_target = 0xFFFF;
        int rb = phys_rw(g_base + RI_BLANK_ST, &no_st, 8, 1), rt = phys_rw(g_base + RI_ST + 0x18, &g_ri_target, 4, 1);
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
            if (!rc_rd(as + 0xC, &o, 4) && !rc_rd(as + 0x2C, &fx, 4) && (o != g_ri_ord || fx != g_ri_fx))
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
    uint32_t ver = 0; phys_rw(g_base + RI_ST + 0x2C, &ver, 4, 0);
    if (ver != RI_MAGIC) { static const uint8_t z[0x80]; if (phys_rw(g_base + RI_ST, (void *)z, sizeof z, 1)) return -1; }
    float gn = 1.0f / 32768.0f; uint32_t m = RI_MAGIC;
    return phys_rw(g_base + RI_ST, &g_ri_malloc, 8, 1) | phys_rw(g_base + RI_ST + 0x18, &g_ri_target, 4, 1) |
           (ver != RI_MAGIC ? phys_rw(g_base + RI_ST + 0x20, &gn, 4, 1) : 0) | phys_rw(g_base + RI_ST + 0x2C, &m, 4, 1);
}
static void ri_install(void) {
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
   "current track of a station" 0x1B482B0 answers NULL (no track) for Custom: 20-byte cave RI_BLANK compares rdi with the
   unlocked station pointer (bss RI_BLANK_ST, written here) and otherwise chains to the notrack cave 0xE802170
   (Custom radio group: site 0x1B482B0 -> 0xE802170). All 19 callers handle NULL. */
#define RI_BLANK    0xE802400u     /* own memory block (was 0x8F6AFE0) */
/* v2 (37 B, runs/radiomulti/blank2/blank2.asm): also NULL for the live label hop station (own RI_BLANK_HOP, 0 = none), so
   the hop never shows that station's own song title under Custom (flicker, console 2026-12-03) */
#define RI_BLANK_HOP 0xE802438u
static const uint8_t RI_BLANK_CODE[37] = { 0x48, 0x8b, 0x05, 0x71, 0x4a, 0xfc, 0xff, 0x48, 0x39, 0xc7, 0x74, 0x11, 0x48, 0x8b, 0x05,
                                           0x25, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x08, 0x48, 0x39, 0xc7, 0x75, 0x03, 0x31,
                                           0xc0, 0xc3, 0xe9, 0x4b, 0xfd, 0xff, 0xff };
static const uint8_t NOTRACK_JMP[7] = { 0xe9, 0xbb, 0x9e, 0xcb, 0x0c, 0x90, 0x90 };   /* Custom radio group: site -> notrack cave 0xE802170 */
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
/* Custom stays on the vehicle radio (issues #253, #207; ShuaBlue on #250). The vehicle radio update 0xE422C0 asks the
   emitter every frame while it plays whether it must leave its station: vehicle emitter vtable slot 0x20 (RVA
   0xA350FC0) = 0x1715B40, true when the station is locked, hidden (player's vehicle) or its +0x64C is 0.0, and the car
   then retunes to wheel entry 0 in the same frame. The game zeroes Custom's +0x64C whenever the hidden station's own
   controller stops (ri_keep_playable), so a repair after the fact always came too late: 16 repairs in one session and
   a plane mission that kept switching away even with 50 ms polling. Cave RI_STAY (asm/ri_stay.asm) takes the slot,
   calls the original and turns its "leave" into "stay" for Custom's station (RI_BLANK_ST, kept by ri_song), counting
   each one at RI_STAY_CNT. Every other station gets the original answer. One 8-byte vtable write, refused when the
   slot holds anything else (other game build). */
#define RI_STAY      0xE802480u
#define RI_STAY_CNT  0xE8024B8u
#define RI_STAY_SLOT 0xA350FC0u
#define RI_STAY_ORIG 0x1715B40u
static const uint8_t RI_STAY_CODE[50] = { 0x55, 0x48, 0x89, 0xe5, 0x53, 0x50, 0x48, 0x89, 0xf3, 0xe8, 0xb2, 0x36, 0xf1, 0xf2, 0x84,
                                          0xc0, 0x74, 0x19, 0x48, 0x8b, 0x0d, 0xdf, 0x49, 0xfc, 0xff, 0x48, 0x85, 0xc9, 0x74, 0x0d,
                                          0x48, 0x39, 0xcb, 0x75, 0x08, 0xff, 0x05, 0x0f, 0x00, 0x00, 0x00, 0x31, 0xc0, 0x48, 0x83,
                                          0xc4, 0x08, 0x5b, 0x5d, 0xc3 };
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
   Custom's name on the wheel is the game text object of key 0xFD094486 ({vtable VA 0xA7B7D20, char*}, captured by
   rc_cap_install / rc_cap_poll at CAP_RES). Its string pointer goes to one of two buffers of ours in free bss, used in
   turn so the game never reads a half-written text: "<station>~n~<song>" while the radio is on (~n~ = the game's line
   break), "<station>" when off (the current folder's name, see ri_label). The song name is the staging text vi-radio.elf
   writes (0xE7C6CC0). The wheel builds the label when its selection changes, so a new song shows the next time the
   wheel moves onto Custom.
   First wheel view: the object has been at VA 0x80616726D10 on every launch (lowbit); while the capture waits, it is
   checked (class + the rest of "Thrillbilly Mud Club Radio") and filled into the capture slot, so rc_cap_poll finishes
   before anyone opens the wheel. Not that object: the capture waits for the wheel as before. */
#define RI_STG     0xE7C6CC0u                    /* song name, written by vi-radio.elf */
/* The two label buffers live in the own block since the playlist hint (0x80 bss bytes each left about 50 bytes for the
   song once the hint had L3 too). The old bss pair still counts as ours when a payload of this version takes over a game
   an older one set up (its text object keeps pointing there until the next write); it is never written again. */
#define RI_LBL_A   0xE810000u
#define RI_LBL_B   0xE810100u
#define RI_LBL_N   0x100u
#define RI_LBL_OLD_A 0xE7C6D80u
#define RI_LBL_OLD_B 0xE7C6E80u
#define RI_LBL_OBJ 0x80616726D10ull
static int lv_first_title(void);
static uint64_t g_lbl_obj, g_lbl_orig; static char g_lbl_last[RI_LBL_N]; static int g_lbl_pre, g_lbl_on;
static int g_lv_req; static int64_t g_lv_req_t; static char g_lv_prev[RI_LBL_N];   /* live label: the text changed (lv_tick) */
/* The game rebuilds its text now and then (console 2026-12-07: the captured object's memory held other data after some
   rests, and the wheel showed "Thrillbilly Mud Club Radio" with no song and no hint): the wheel then gets a new object
   for key 0xFD094486. Arm the one-shot capture again, so the next wheel view of Custom finds it and writes "Custom" into
   it, as at the first view. Only when the object stays wrong for 10 s while the game runs: while the game is suspended
   for rest mode, the object reads wrong for a moment and is fine again after the wake (console 2026-12-07). The game
   runs while the inject cave's call count (RS +0x30) keeps moving; a second without it starts the 10 s again.
   Wrong = gone (empty, unreadable, not the text class, no string), or holding another text after it had worked (the
   game reused it); one that never held Custom's name is left alone as before. Only while the site is the names jump
   (else the icon hook has it), at most every 10 s, 30 times per game. The first-view address RI_LBL_OBJ is not used
   again: it held for the game's first text load only. */
static uint64_t g_lbl_good, g_lbl_lost; static uint32_t g_lbl_calls; static int g_lbl_rearms, g_lbl_bad, g_lbl_blips;
static int64_t g_lbl_rearm_t, g_lbl_live_t, g_lbl_ran_t, g_lbl_seen_t;
static void ri_label_lost(uint64_t obj, const char *why) {
    int64_t now = now_ms(); uint32_t calls = 0;
    phys_rw(g_base + RI_ST + 0x30, &calls, 4, 0);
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
    if (!obj || obj != g_lbl_obj || rc_rd(obj, &vt, 8) || vt != g_base + 0xA7B7D20u - 0x400000u || rc_rd(obj + 8, &str, 8) ||
        (str != g_base + RI_LBL_A && str != g_base + RI_LBL_B && str != g_base + RI_LBL_OLD_A && str != g_base + RI_LBL_OLD_B)) return 0;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 1) || phys_rw(g_base + CAP_RES + 8, &one, 4, 1)) return 0;
    g_rc_cap = 2;
    lg("Radio: name object %llx still carries our label: kept, no new capture", (unsigned long long)obj);
    return 1;
}
static void ri_label(void) {
    if (g_rc_cap == 1 && !g_lbl_pre) {             /* first view: fill the capture slot ourselves (lowbit) */
        uint32_t hits = 0; uint64_t vt = 0, str = 0; char tail[20] = {0};
        g_lbl_pre = -1;
        if (!phys_rw(g_base + CAP_RES + 8, &hits, 4, 0) && !hits && !rc_rd(RI_LBL_OBJ, &vt, 8) && vt == g_base + 0xA7B7D20u - 0x400000u &&
            !rc_rd(RI_LBL_OBJ + 8, &str, 8) && str && !rc_rd(str + 7, tail, 19) && !memcmp(tail, "illy Mud Club Radio", 19)) {
            uint64_t o = RI_LBL_OBJ; uint32_t one = 1;
            if (!phys_rw(g_base + CAP_RES, &o, 8, 1) && !phys_rw(g_base + CAP_RES + 8, &one, 4, 1)) { g_lbl_pre = 1; lg("Radio inject: name object %llx filled in before the first wheel view", (unsigned long long)o); }
        } else lg("Radio inject: name object not at %llx this time: the capture waits for the wheel", (unsigned long long)RI_LBL_OBJ);
    }
    if (g_rc_cap != 2) return;
    if (!g_fic_loaded) fic_load();
    uint64_t obj = 0, vt = 0, str = 0, a = g_base + RI_LBL_A, b = g_base + RI_LBL_B;
    if (phys_rw(g_base + CAP_RES, &obj, 8, 0)) return;
    if (!obj || rc_rd(obj, &vt, 8)) { ri_label_lost(obj, "is gone (unreadable): the game rebuilt its text"); return; }
    if (vt != g_base + 0xA7B7D20u - 0x400000u || rc_rd(obj + 8, &str, 8) || !str) {
        ri_label_lost(obj, "is no text object any more: the game rebuilt its text"); return;
    }
    int mine = str == a || str == b, old = str == g_base + RI_LBL_OLD_A || str == g_base + RI_LBL_OLD_B;
    if (obj != g_lbl_obj) { g_lbl_obj = obj; g_lbl_orig = 0; g_lbl_last[0] = 0; }
    if (!mine && !old) {   /* take the object only while it still holds the hidden station's own name: if the game reused it for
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
    rc_rd(g_base + 0xDCEC6C0u, &ro, 8); if (ro) rc_rd(ro + 0x1008, &on, 1);
    static int seen; static int64_t seen_t;
    if (on != seen) { seen = on; seen_t = now_ms(); }
    if (now_ms() - seen_t >= 500) g_lbl_on = seen == 1;
    phys_rw(g_base + RI_STG, song, sizeof song - 1, 0);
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
    if (!rc_rd(g_base + 0xDCEC6C0u, &ro, 8) && ro && !rc_rd(ro + 0xF68, &c, 8) && c && !rc_rd(c + 8, &id, 2) && id == g_lv_mute) g_lv_mute_end = now;
    if (now < g_lv_mute_end) return;
    lv_hop_clear();
    lg("Radio live label: hop station back to its own music");
}
/* Live label (RADIO-INJECT.md sec. 8). Method from lowbit's viradio (PR #122, label.c label_refresh, reused with the
   user's permission): the wheel builds a station's label only on a selection change, which it queues as a script event
   for listener 0x2C790E9C in the queued-script-event manager [RVA 0xE7688E0] (+0x10 lock, +0x30 bucket count low 28 bits,
   +0x38 buckets of 0x210 B: 16 control bytes + 16 entries {u64 key, u32 cap, u32 count, u32 head, u32 pad, u64 ring of
   24-B events}; dispatcher 0x524FD30 pops ring[head], head = (head + 1) % cap, count-- under the lock [seen]). Event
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
#define LV_EVENTS 0xE7688E0u
#define LV_LISTEN 0x2C790E9Cull
#define LV_SELECT 0x984750E7u
#define LV_LIST   0x25F3C684u                    /* low half of the event's list value; the high half changes per launch (console 2026-12-03: 0x282C0DFC / lowbit 0x0D2342B2) */
#define LV_PAD_RX 0xE063670u                      /* pad 0 +0x40 RX, +0x44 RY floats (GYRO-SYSTEM.md; right stick verified) */
/* queue slot [seen, runs\lvbug\LVBUG.md]: +0 u32 key (+4 junk), +8 cap, +0xC count, +0x10 head (pop), +0x14 TAIL (push:
   the game's push 0x2FAE110 writes ring[tail], tail = (tail + 1) % cap, count + 1). Healthy: (head + count) % cap == tail.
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
    if (rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro || rc_rd(ro + 0x964, wheel, 4) || *wheel < 2 || *wheel > 64 ||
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
static uint64_t lv_cur(void) { uint64_t ro = 0, c = 0; if (rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro || rc_rd(ro + 0xF68, &c, 8)) return 0; return c; }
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
    kernel_proc_copyin(g_pid, &zero, (intptr_t)(g_lv.entry + 12), 4);
    kernel_proc_copyin(g_pid, &head, (intptr_t)(g_lv.entry + 0x14), 4);   /* tail back too */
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
                uint32_t t = q.tail; int r = kernel_proc_copyin(g_pid, &t, (intptr_t)(e + 0x10), 4);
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
   uses the donor station's icon key (The Vault). That row's texture is swapped for ours; anything failing = The Vault stays.
   1. ri_iconhook (runs/radioinject/icon.c, 312 B at RI_ICONHOOK) is chained in front of the names cave at the text
      lookup 0x1F6B340 (a game UI thread). Pass 1: the UI image factory 0x8EE1900(1, 1, &{128, 128}, 0, 0, 0)
      (= RawImage::Create, format 1 RGBA) -> image, count +1. It never makes a GPU texture (+0x10 stays 0, any thread).
   2. image +0x38 -> plane {u32 w, u32 h, u64 pitch, u64 size, u8 *data}: 128 rows of 512 B from RI_ICON_RGBA (ri_icon.h,
      made from one .rgba file by the Makefile; /data/leonida-ee/radio/icon-bgra.txt swaps R and B for a test).
   3. Pass 2: the hook starts one helper thread (libkernel pthread_create) that calls GetTexture 0x8EF1290(image, tm)
      (image vtable slot 22) with tm = [[0xAF8D9F0] + 0x9E80] (UI HAL's texture manager, vtable 0xA3E59A8; the other HAL
      0xAF8D9F8 as fallback). Off the render thread that call queues the texture and waits until the render thread made it,
      so only our helper waits. Result: [image+0x10] = texture (vtable 0xA3E5C50), [[tex+0x60]] = grcTexture (128x128).
   4. Row of an icon key (game 0x2917FA0, read here without calling it): bucket [0xE379C10 + (key & 0xFFF) * 8], count
      u16 [0xE377C00 + (key & 0xFFF) * 2], u64 entries whose low 41 bits == key >> 23; object = [[0xE376C00 + page * 8]] +
      off (page = bits 41..48, off = (bits 49..63) * 8). Slot = [0xE76F230] + (u16 [object + 6] << 4): +0 texture,
      bytes +0xC / +0xE both non-zero = in use. The row exists only after the wheel drew it once.
   5. Never ours in the slot when the game drops it (ic_follow, every 50 ms): dropping it (loading a save) frees
      [object + 0x18] through the streaming allocator, and ours is not from that pool -> int 0x41 / SIGBUS (issue #135).
      Ours while playing; the game's own texture (g_ic_orig) back as soon as the game pauses (a save is loaded from the
      pause menu) or the slot stops being in use. Only while the wheel is open was too late: the wheel takes its icon
      when it opens, so a 50 ms poll gave ours on some opens and The Vault's on others. */
#include "ri_icon.h"
#include "ri_iconhook.h"
#define RI_ICONHOOK 0x8F6AE70u     /* stays in the eboot cave: moved to the own block, the game closed when the wheel was scrolled (console 2026-12-02); it starts a game thread (icon_worker) */
#define RI_IC       0xE7C6E50u                 /* {u32 req, u32 done, u64 img, u64 tm, u64 pthread_create, u64 tex} 0x28 B */
#define RI_HAL_A    0xAF8D9F0u                 /* bss pointers to the two UI HALs; HAL +0x9E80 = texture manager */
#define RI_HAL_B    0xAF8D9F8u
#define RI_TM_VT    0xA3E59A8u                 /* texture manager vtable (RVA) */
#define RI_TEX_VT   0xA3E5C50u                 /* UI texture vtable (RVA; VA 0xA7E5C50) */
static int g_ic;                              /* 0 not yet, 1 waiting for the image, 3 waiting for its texture, 2 ready, -1 off */
static int64_t g_ic_t;
static uint64_t g_ic_tex, g_ic_orig, g_ic_slot, g_ic_img;
static int g_ic_wait_log;
static const uint8_t IC_NAMES_JMP[8] = { 0xe9, 0x3b, 0x05, 0x00, 0x07, 0x90, 0x90, 0x90 };
static int tex_dims_ok(uint64_t t, int want128) {
    uint16_t wh[2] = {0};
    if (t < 0x100000000ull || (t & 7) || rc_rd(t + 0x38, wh, 4)) return 0;
    return want128 ? wh[0] == 0x80 && wh[1] == 0x80 : wh[0] >= 1 && wh[0] <= 4096 && wh[1] >= 1 && wh[1] <= 4096;
}
static void ic_site_back(void) {             /* text lookup site back to the names jump (only if it is ours) */
    uint8_t site[8]; int32_t rel = (int32_t)(RI_ICONHOOK - (CAP_SITE + 5));
    if (!phys_rw(g_base + CAP_SITE, site, 8, 0) && site[0] == 0xe9 && !memcmp(site + 1, &rel, 4)) phys_rw(g_base + CAP_SITE, (void *)IC_NAMES_JMP, 8, 1);
}
static int ic_site_hook(void) {
    uint8_t site[8]; int32_t rel = (int32_t)(RI_ICONHOOK - (CAP_SITE + 5));
    uint8_t hj[8] = { 0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90 }; memcpy(hj + 1, &rel, 4);
    if (phys_rw(g_base + CAP_SITE, site, 8, 0) || memcmp(site, IC_NAMES_JMP, 8)) { lg("Radio icon: text lookup site is not the payload names jump: The Vault icon stays"); return -1; }
    return phys_rw(g_base + CAP_SITE, hj, 8, 1);
}
/* No text lookup within 10 s of a request (#276: seen after a game restart, the hook then gave up for the whole game).
   The site goes back to the names jump and the request block stays as it is; while the radio wheel is open (it asks for
   text) the site is hooked again, at most 3 times per step. A request a game thread has taken (req = step + 1) is waited
   for, never written again. Anything else: The Vault icon, as before. */
static int g_ic_wait, g_ic_retries;           /* site back, waiting for the radio wheel; re-hooks of this step */
static void ic_lookup_wait(uint32_t step) {    /* step = the request: 1 image, 3 texture */
    int64_t now = now_ms(); uint32_t req = 0; const char *what = step == 1 ? "image" : "texture";
    if (!g_ic_wait && now - g_ic_t <= 10000) return;
    if (phys_rw(g_base + RI_IC, &req, 4, 0)) req = 0;
    if (g_ic_wait) {
        if (req == step + 1) { g_ic_wait = 0; g_ic_t = now; return; }   /* taken just as the site went back */
        if (req == step && g_ic_retries < 3) {
            if (!g_rw_cb) return;
            if (!ic_site_hook()) { g_ic_wait = 0; g_ic_t = now; lg("Radio icon: radio wheel open: asking again for the %s (%d of 3)", what, ++g_ic_retries); return; }
        }
    } else if (req == step && g_ic_retries < 3) {
        ic_site_back(); g_ic_wait = 1;
        lg("Radio icon: no text lookup in 10 s (%s step): asking again when the radio wheel is open", what);
        return;
    }
    ic_site_back(); g_ic = -1; g_ic_wait = 0;
    lg("Radio icon: no text lookup for the %s (request %u, %d retries): The Vault icon stays", what, req, g_ic_retries);
}
static uint64_t ic_tm(void) {                 /* the UI texture manager (checked by its vtable) */
    static const uint32_t hals[2] = { RI_HAL_A, RI_HAL_B };
    for (int i = 0; i < 2; i++) {
        uint64_t hal = 0, tm = 0, vt = 0, rt = 0;
        if (phys_rw(g_base + hals[i], &hal, 8, 0) || !hal || rc_rd(hal + 0x9E80, &tm, 8) || !tm || rc_rd(tm, &vt, 8)) continue;
        rc_rd(tm + 0x48, &rt, 8);
        lg("Radio icon: HAL %c %llx texture manager %llx vt %llx render thread %llx", 'A' + i, (unsigned long long)hal,
           (unsigned long long)tm, (unsigned long long)(vt - g_base), (unsigned long long)rt);
        if (vt == g_base + RI_TM_VT) return tm;
    }
    return 0;
}
static uint64_t ic_pthread_create(void) {
    static const char *const libs[] = { "libkernel.sprx", "libkernel_web.sprx", "libkernel_sys.sprx" };
    uint32_t h = 0; intptr_t f = 0;
    for (int i = 0; i < 3 && !f; i++) if (!kernel_dynlib_handle(g_pid, libs[i], &h) && h) f = kernel_dynlib_dlsym(g_pid, h, "pthread_create");
    return (uint64_t)f;
}
/* validator: image +0x10 == tex, tex vtable 0xA3E5C50, [[tex+0x60]] = grcTexture 128x128 */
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
   k|songs|cover 0/1|name per folder) and covers/<k>.rgba (128x128 RGBA). The steps below make ONE texture per folder
   (its cover, else the VI icon), all ours and all pinned; the image hook hands the wheel the current folder's one.
   L3 with the wheel open on Custom = next folder (rc_pad). Nothing of ours goes into
   game-owned memory: the folder switch only changes OUR pointer IP_OURS. */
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
static void ri_icon(void) {
    if (!RI_OWN_ICON) return;
    if (g_ic < 0 || !g_ri_iconkey || g_rc_cap == 1) return;   /* the name capture owns the site until it is done */
    if (g_ic == 0) { g_ic_wait = 0; g_ic_retries = 0; }
    if (g_ic == 0 && !g_fic_i && !g_fic_loaded) fic_load();
    if (g_ic == 0 && g_fic_i) {               /* next folder's picture: same steps, fresh request block */
        uint64_t ic[5] = { 1, 0, 0, 0, 0 };
        if (phys_rw(g_base + RI_IC, ic, sizeof ic, 1) || ic_site_hook()) { lg("Radio icon: start failed (folder %d)", g_fic_i); ic_site_back(); g_ic = -1; return; }
        g_ic = 1; g_ic_t = now_ms();
        lg("Radio icon: asking the game for folder %d's 128x128 image", g_fic_i);
        return;
    }
    if (g_ic == 0) {
        uint32_t req = 0, done = 0; uint64_t img = 0, tex = 0;
        phys_rw(g_base + RI_IC, &req, 4, 0); phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        phys_rw(g_base + RI_IC + 8, &img, 8, 0); phys_rw(g_base + RI_IC + 0x20, &tex, 8, 0);
        if (img && done == 3) {                       /* texture made by an earlier payload in this game */
            g_ic = -1; g_ic_img = img;
            if (!(g_ic_tex = ic_check_tex(img, tex))) return;
            g_ic = 2; g_ic_wait_log = 0;
            lg("Radio icon: texture %llx from an earlier payload in this game", (unsigned long long)g_ic_tex); return;
        }
        if (img && (done == 2 || req == 3)) { g_ic = 3; g_ic_t = now_ms(); g_ic_img = img; lg("Radio icon: texture still pending from an earlier payload"); return; }
        if (img && done == 1) { g_ic = 1; g_ic_t = now_ms(); lg("Radio icon: image %llx from an earlier payload in this game", (unsigned long long)img); }
        else {
            uint8_t cave[RI_ICONHOOK_LEN], cur[RI_ICONHOOK_LEN];
            g_ic = -1;
            hexb(RI_ICONHOOK_HEX, cave, RI_ICONHOOK_LEN);
            if (phys_rw(g_base + RI_ICONHOOK, cur, sizeof cur, 0)) return;
            if (memcmp(cur, cave, sizeof cave)) {
                for (size_t i = 0; i < sizeof cur; i++) if (cur[i]) { lg("Radio icon: hook area 0x%x not free (older icon hook? restart the game): The Vault icon stays", RI_ICONHOOK); return; }
                if (phys_rw(g_base + RI_ICONHOOK, cave, sizeof cave, 1) || phys_rw(g_base + RI_ICONHOOK, cur, sizeof cur, 0) || memcmp(cur, cave, sizeof cave)) { lg("Radio icon: hook write failed"); return; }
            }
            uint64_t ic[5] = { 1, 0, 0, 0, 0 };            /* req 1, done 0 | img | tm | pthread_create | tex */
            if (phys_rw(g_base + RI_IC, ic, sizeof ic, 1) || ic_site_hook()) { lg("Radio icon: start failed"); ic_site_back(); return; }
            g_ic = 1; g_ic_t = now_ms();
            lg("Radio icon: asking the game for a 128x128 image (site 0x%x -> 0x%x)", CAP_SITE, RI_ICONHOOK);
            return;
        }
    }
    if (g_ic == 1) {
        uint32_t done = 0; uint64_t img = 0;
        phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (!done) { ic_lookup_wait(1); return; }
        g_ic_wait = 0; g_ic_retries = 0;             /* the texture step has its own 3 */
        ic_site_back();
        g_ic = -1;
        phys_rw(g_base + RI_IC + 8, &img, 8, 0);
        struct { uint32_t w, h; uint64_t pitch, size, data; } d = {0};
        uint64_t dp = 0, link = 0;
        if (!img || rc_rd(img + 0x38, &dp, 8) || !dp || rc_rd(dp, &d, sizeof d)) { lg("Radio icon: factory gave no image (%llx): The Vault icon stays", (unsigned long long)img); return; }
        if (d.w != 0x80 || d.h != 0x80 || d.pitch < 0x200 || d.pitch > 0x2000 || d.size < d.pitch * 128 || !d.data) {
            lg("Radio icon: image %llx is %ux%u pitch %llu size %llu data %llx: not used", (unsigned long long)img, d.w, d.h,
               (unsigned long long)d.pitch, (unsigned long long)d.size, (unsigned long long)d.data); return;
        }
        if (rc_rd(img + 0x10, &link, 8) || link) { lg("Radio icon: image %llx already has a texture %llx: not used", (unsigned long long)img, (unsigned long long)link); return; }
        int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
        static uint8_t row[512];
        const uint8_t *src = fic_pixels(g_fold);     /* the one picture starts with the current folder's cover */
        g_ip_px = g_fold;
        for (int r = 0; r < 128; r++) {               /* pixels BEFORE the texture is made: the render thread copies them */
            memcpy(row, src + r * 512, 512);
            if (bgra) for (int x = 0; x < 512; x += 4) { uint8_t t = row[x]; row[x] = row[x + 2]; row[x + 2] = t; }
            /* phys_rw, not kernel_proc_copyin: when the last row crosses into a new page, copyin zeroed the heap header
               right after the buffer and the game's allocator crashed later (console 2026-12-09) */
            if (phys_rw(d.data + (uint64_t)r * d.pitch, row, 512, 1)) { lg("Radio icon: pixel write failed at row %d", r); return; }
        }
        lg("Radio icon: our 128x128 picture in image %llx (data %llx pitch %llu%s)", (unsigned long long)img,
           (unsigned long long)d.data, (unsigned long long)d.pitch, bgra ? ", BGRA" : "");
        uint64_t tm = ic_tm(), pc = ic_pthread_create();
        if (!tm || !pc) { lg("Radio icon: texture manager %llx / pthread_create %llx missing: The Vault icon stays", (unsigned long long)tm, (unsigned long long)pc); return; }
        uint64_t zero = 0; uint32_t req = 3;
        if (phys_rw(g_base + RI_IC + 0x10, &tm, 8, 1) || phys_rw(g_base + RI_IC + 0x18, &pc, 8, 1) || phys_rw(g_base + RI_IC + 0x20, &zero, 8, 1) ||
            phys_rw(g_base + RI_IC, &req, 4, 1) || ic_site_hook()) { lg("Radio icon: texture step start failed"); ic_site_back(); return; }
        g_ic = 3; g_ic_t = now_ms(); g_ic_img = img;
        lg("Radio icon: asking the render thread for the texture (helper thread, manager %llx)", (unsigned long long)tm);
        return;
    }
    if (g_ic == 3) {
        uint32_t done = 0; uint64_t tex = 0;
        phys_rw(g_base + RI_IC + 4, &done, 4, 0);
        if (done >= 2) { ic_site_back(); if (g_ic_wait) { g_ic_wait = 0; g_ic_t = now_ms(); } }   /* taken while we waited */
        if (done == 4) { g_ic = -1; lg("Radio icon: helper thread did not start: The Vault icon stays"); return; }
        if (done != 3) {
            if (done < 2) ic_lookup_wait(3);
            else if (done == 2 && now_ms() - g_ic_t > 15000) { g_ic = -1; lg("Radio icon: texture not made in 15 s (render thread did not serve it): The Vault icon stays"); }
            return;
        }
        g_ic = -1;
        phys_rw(g_base + RI_IC + 0x20, &tex, 8, 0);
        uint64_t g = ic_check_tex(g_ic_img, tex);
        if (!g) { if (g_fic_i) { g_fic_n = g_fic_i; g_ic = 2; g_ic_tex = g_fic_tex[0]; g_ic_img = g_fic_img[0]; lg("Radio folders: only %d folder picture(s)", g_fic_n); } return; }
        lg("Radio icon: texture %llx made in %lld ms, grcTexture %llx 128x128 (folder %d)", (unsigned long long)tex, (long long)(now_ms() - g_ic_t),
           (unsigned long long)g, g_fic_i);
        if (g_fic_i < FIC_MAX) { g_fic_img[g_fic_i] = g_ic_img; g_fic_tex[g_fic_i] = g; g_fic_ui[g_fic_i] = tex; }
        ++g_fic_i;   /* v3 live icon (console 2026-12-04: pixels written into the shown picture appear at once, wheel open):
                        ONE picture for all folders; a folder switch copies that folder's pixels into it (ip_folder_changed) */
        g_ic_img = g_fic_img[0]; g_ic_tex = g_fic_tex[0];
        g_ic = 2; g_ic_wait_log = 0;
    }
}
/* Own VI icon v3 (runs/iconfix/ICONFIX.md, console 2026-12-03 crash): the old slot swap (ic_follow, removed) put OUR texture into the game's
   streaming icon slot; when the game unloads icons (area streaming, any time) its free 0x2EDA50 -> 0x8480C50 frees the slot
   texture through the streaming pool and ours is not from it -> int 0x41 at 0x8480CA5. v3 never writes the slot: a hook
   in 0x2402ED0 (UI image from icon key; site 0x2402FB0 reads slot +0) hands OUR texture to the image wrap only when the
   key is Custom's (donor key), every other key and every free stays the game's own. Our texture gets one extra ref
   (+0x46) before the hook ever sees it, so no game release can free it. */
/* Own VI icon v3 / iconpick v2 (runs/iconhold/ICONHOLD.md): the hook at 0x2402FB0 hands the wheel OUR picture for
   Custom's icon key, and the cave itself checks before every hand-out that our image still links our UI texture and
   our grcTexture is still pinned (refcount >= 2); otherwise the game's own texture is used. icon.c holds the image
   (+1 at [img+8]); each grcTexture gets +1 at [grc+0x46] before it is published. Nothing of ours is ever put into
   game-owned memory; folders = one fixed entry per folder, switching = one 8-byte store. */
#include "iconpick2.h"                      /* IP2_CAVE_LEN / IP2_CAVE_HEX (runs/iconhold, check_iconpick2.py ALL OK) */
#define IP_CAVE    0xE802D00u
#define IP_KEY     (IP_CAVE + 0x80)         /* u64 Custom's icon key (donor) */
#define IP_CUR     (IP_CAVE + 0x88)         /* u64 address of the entry handed out, 0 = off (game's own texture) */
#define IP_SEEN    (IP_CAVE + 0x90)         /* u32 seen | used | calls | refused (game writes) */
#define IP_LAST    (IP_CAVE + 0xA0)         /* u64 last key (game writes) */
#define IP_PINNED  (IP_CAVE + 0xA8)         /* u64 folder 0 grc after its pin (payload only) */
#define IP_ENT(k)  (IP_CAVE + 0xC0 + (k) * 0x18)   /* {u64 grc, u64 img, u64 uitex}: written once, then read-only */
#define IP_SIZE    0x240
#define IP_SITE    0x2402FB0u
static const uint8_t IP_SITE_ORIG[8] = { 0x48, 0x8b, 0x31, 0x48, 0x85, 0xf6, 0x74, 0x28 };
static const uint8_t IP_SITE_NEW[8]  = { 0xe9, 0x4b, 0xfd, 0x3f, 0x0c, 0x90, 0x90, 0x90 };   /* jmp 0xE802D00; nop x3 */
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
static int ip_alive_k(int k) {
    uint16_t rc = 0; uint64_t g = g_fic_tex[k];
    if (!g || ic_check_tex(g_fic_img[k], g_fic_ui[k]) != g) return 0;   /* ic_check_tex logs a failure */
    return !rc_rd(g + 0x46, &rc, 2) && rc >= 1;
}
static void ip_fill_single(void) {          /* texture from an earlier payload in this game: one folder picture */
    if (g_fic_tex[0] || !g_ic_tex) return;
    uint64_t tex = 0; phys_rw(g_base + RI_IC + 0x20, &tex, 8, 0);
    g_fic_img[0] = g_ic_img; g_fic_tex[0] = g_ic_tex; g_fic_ui[0] = tex;
    if (g_fic_i < 1) g_fic_i = 1;
}
static int ip_npics(void) { return g_fic_i < 1 ? 1 : g_fic_i > FIC_MAX ? FIC_MAX : g_fic_i; }
static void ip_publish(void) {              /* ONE 8-byte store: the cave sees the old entry or the new one, never a mix */
    int k = g_fold < ip_npics() && g_fic_tex[g_fold] ? g_fold : 0;
    uint64_t e = g_base + IP_ENT(k);
    phys_rw(g_base + IP_CUR, &e, 8, 1);
}
/* folder switch: copy the folder's 128x128 RGBA into OUR shown picture's pixel memory. Console 2026-12-04 (peeka /
   pokea): grcTexture +0x18 = pixel memory, linear RGBA, pitch 512, 64 KB, identical to the uploaded rows; a write shows
   at once even with the wheel open. Only our own pinned picture is written (validated first: alive, 128x128). */
static void ip_folder_changed(void) {
    if (g_ip != 2 || !g_fic_tex[0] || !ip_alive_k(0)) return;
    uint64_t g = g_fic_tex[0], mem = 0;
    /* console 2026-12-04: the pixel memory is not always 4 KB aligned (1061e2ac00), so instead of guessing from the
       address, check its CONTENT: first and last row must be exactly the pixels we put in (folder g_ip_px) */
    if (!tex_dims_ok(g, 1) || rc_rd(g + 0x18, &mem, 8) || mem < 0x100000000ull || (mem & 0xFF)) {
        lg("Radio folders: picture memory not found (%llx): icon stays", (unsigned long long)mem); return;
    }
    int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
    static uint8_t buf[128 * 512], want[512], got[512];
    /* g_ip_px first; then every other folder (console 2026-12-04: after a payload swap mid-game the shown picture still
       holds the folder the EARLIER payload wrote, while this one starts at folder 0) */
    int hit = -1;
    for (int i = -1; i < g_fic_n && hit < 0; i++) {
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
    if (hit < 0) { lg("Radio folders: memory %llx is not one of our pictures: icon stays", (unsigned long long)mem); return; }
    if (hit != g_ip_px) { lg("Radio folders: shown picture is folder %d (an earlier payload's), not %d", hit, g_ip_px); g_ip_px = hit; }
    const uint8_t *px = fic_pixels(g_fold);
    memcpy(buf, px, sizeof buf);
    if (bgra) for (size_t i = 0; i < sizeof buf; i += 4) { uint8_t t = buf[i]; buf[i] = buf[i + 2]; buf[i + 2] = t; }
    int r = phys_rw(mem, buf, sizeof buf, 1);    /* not kernel_proc_copyin (see the pixel writes in ri_icon) */
    if (!r) g_ip_px = g_fold;
    lg("Radio folders: folder %d picture written into the shown icon (%llx) rc %d", g_fold, (unsigned long long)mem, r);
}

/* back to "make our pictures again" (after the game's UI dropped them: only seen at the game's core shutdown so far) */
static void ip_rebuild(void) {
    uint64_t zero = 0; phys_rw(g_base + IP_CUR, &zero, 8, 1);   /* cave refuses from now on: The Vault icon */
    if (++g_ip_rebuilds > 2) { g_ip = -1; lg("Radio icon: pictures lost again: The Vault icon for this game"); return; }
    g_ic = 0; g_fic_i = 0; g_fic_loaded = 0; g_ic_tex = 0; g_ic_img = 0; g_ip_pinned = 0;          /* old objects: left as they are (leak) */
    memset(g_fic_tex, 0, sizeof g_fic_tex); memset(g_fic_img, 0, sizeof g_fic_img); memset(g_fic_ui, 0, sizeof g_fic_ui);
    uint64_t z8 = 0; phys_rw(g_base + IP_PINNED, &z8, 8, 1);
    uint64_t zic[5] = {0}; phys_rw(g_base + RI_IC, zic, sizeof zic, 1);   /* else ri_icon would take the OLD image (done 3) */
    g_ip = 1; lg("Radio icon: our pictures were dropped by the game's UI: making them again (%d)", g_ip_rebuilds);
}
static void ip_tick(void) {                 /* every 250 ms (ri_tick) */
    static int64_t t_log;
    if (g_ip < 0 || !g_ri_iconkey) return;
    if (g_ip == 0) { int r = ip_install(); if (r == -2) g_ip = -1; else if (!r) g_ip = 1; return; }
    if (g_ip == 1) {
        if (g_ic != 2 || !g_ic_tex) return;
        ip_fill_single();
        int n = g_ip_pinned;                /* pin +1 at u16 [grc+0x46] BEFORE any game code can see the grc (unchanged) */
        for (; n < ip_npics(); n++, g_ip_pinned = n) {
            uint64_t g = g_fic_tex[n]; uint16_t rc = 0;
            if (!g) continue;
            if (n == 0) { uint64_t p0 = 0; phys_rw(g_base + IP_PINNED, &p0, 8, 0); if (p0 == g) continue; }
            if (rc_rd(g + 0x46, &rc, 2)) return;
            uint16_t rc1 = (uint16_t)(rc + 1);
            if (rc_wr(g + 0x46, &rc1, 2)) { lg("Radio icon: pin failed: The Vault icon stays"); g_ip = -1; return; }
            if (n == 0) phys_rw(g_base + IP_PINNED, &g, 8, 1);
            lg("Radio icon: folder %d texture %llx refcount %u -> %u (pinned)", n, (unsigned long long)g, rc, rc1);
        }
        for (int k = 0; k < ip_npics(); k++) {                       /* entries: written once, before ip_cur points at them */
            if (!g_fic_tex[k]) continue;
            if (!ip_alive_k(k)) { g_ip = -1; return; }
            uint64_t e[3] = { g_fic_tex[k], g_fic_img[k], g_fic_ui[k] };
            if (phys_rw(g_base + IP_ENT(k), e, sizeof e, 1)) return;
        }
        ip_publish(); g_ip = 2;
        lg("Radio icon: %d picture(s) ready, folder %d's given to the image hook (validator in the cave)", ip_npics(), g_fold);
        return;
    }
    uint64_t e = 0;                         /* g_ip == 2: the cave already refuses a dropped picture; we only rebuild */
    if (phys_rw(g_base + IP_CUR, &e, 8, 0) || !e) return;
    int k = (int)((e - g_base - IP_ENT(0)) / 0x18);
    if (k < 0 || k >= FIC_MAX || !ip_alive_k(k)) { ip_rebuild(); return; }
    if (now_ms() - t_log > 30000) {
        uint32_t c[4] = {0}; uint64_t last = 0; uint16_t rc = 0;
        t_log = now_ms(); phys_rw(g_base + IP_SEEN, c, 16, 0); phys_rw(g_base + IP_LAST, &last, 8, 0); rc_rd(g_fic_tex[k] + 0x46, &rc, 2);
        lg("Radio icon: images for Custom %u (ours %u, refused %u), all icon images %u, last key %llx, our refcount %u",
           c[0], c[1], c[3], c[2], (unsigned long long)last, rc);
    }
}
/* Station +0x64C is a per-station float, 1.0 on every station. The car radio's station check (emitter vt[0x20],
   0x1715B40) treats a station whose +0x64C is 0.0 as one to leave: while playing it, the radio picks the next station
   in the list (E422C0 near 0xE4416B), so Custom (the last wheel entry) falls back to the first one a moment after
   every pick. The game writes +0x64C only from an audio controller tied to one named station (start 0x3BB4FA0 writes
   its value, stop 0x3BB4F50 writes 0.0, both through 0x3BB4EB0); the hidden station Custom reuses has one, and after
   it stops the station stays at 0.0 for the rest of the game (console 2026-12-10, after rest cycles: Custom 0.0, the
   other 140 stations 1.0; the wheel pick flipped back to station 13 in under a second, Custom stayed off air and the
   player's live broadcast skipped through the songs). Custom is our station: keep it playable. Since the stay cave
   (ri_stay) the car no longer leaves at 0.0, so this repair only keeps Custom's value at the 1.0 every other station
   has (E422C0 also hands it to the emitter's sound as variable 0xA6F24C99); its count says how often the game's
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
    if (!g_ri_st || rc_rd(g_base + 0xDCEC6C0u, &ro, 8) || !ro || rc_rd(ro + 0xF68, &cur, 8) || rc_rd(ro + 0xF98, &veh, 8)) return;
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
/* every 250 ms while the Custom radio is set up; 1 = inject test active (D3 is not used then) */
static int ri_tick(void) {
    if (!g_ri) ri_install();
    if (g_ri != 1) return 0;
    uint32_t ver = 0;
    if (!phys_rw(g_base + RI_ST + 0x2C, &ver, 4, 0) && ver != RI_MAGIC) { lg("Radio inject: state was cleared: written again"); ri_state_write(); }
    ri_song();
    ri_stay();
    ri_label();
    ri_icon();
    ip_tick();
    uint16_t id = 0xFFFF;
    if (g_ri_st && !rc_rd(g_ri_st + 8, &id, 2) && id != g_ri_target) {   /* the station's sound id (it can change) */
        g_ri_target = id; phys_rw(g_base + RI_ST + 0x18, &g_ri_target, 4, 1);
        lg("Radio inject: target = Custom (station %llx) sound id %u", (unsigned long long)g_ri_st, id);
    }
    ri_keep_playable();
    ri_watch_leave();
    {   static int64_t next;
        if (now_ms() >= next) {
            next = now_ms() + 60000;
            uint32_t c[7] = {0}; uint64_t ring = 0; phys_rw(g_base + RI_ST + 0x30, c, 28, 0); phys_rw(g_base + RI_ST + 8, &ring, 8, 0);
            uint32_t pos[2] = {0}, kept = 0; phys_rw(g_base + RI_ST + 0x10, pos, 8, 0);
            if (g_ri_stay == 1) phys_rw(g_base + RI_STAY_CNT, &kept, 4, 0);
            lg("Radio inject: ring %llx w %u r %u target %u calls %u hits %u under %u allocs %u blocks %u, vehicles kept Custom %u times",
               (unsigned long long)ring, pos[0], pos[1], g_ri_target, c[0], c[1], c[2], c[3], c[6], kept);
        }
    }
    return 1;
}
/* D3, every 250 ms (state 2, read only; fields live-confirmed pid 922): radio obj [0xDCEC6C0] +0xF98 = player's vehicle
   (0 on foot), +0xF68 = that radio's station, byte +0x1008 = radio on. Play iff vehicle && station == clone && on. */
static void rc_fast(void) {
    if (!g_game || g_rc_state != 2) return;
    rc_cap_poll();
    if (ri_tick()) {                          /* inject test: the player always runs, the game decides where it is heard */
        if (!g_rc_play) { player_cmd("resume"); g_rc_play = 1; lg("Radio inject: player resume"); }
        return;
    }
    uint64_t obj = 0, veh = 0, cur = 0; uint8_t on = 0;
    rc_rd(g_base + 0xDCEC6C0u, &obj, 8);
    if (obj) { rc_rd(obj + 0xF98, &veh, 8); rc_rd(obj + 0xF68, &cur, 8); rc_rd(obj + 0x1008, &on, 1); }
    int want = obj && veh && cur == g_base + RC_CLONE && on == 1, play = 0;
    static int64_t since;                     /* resume only after the condition held 1.0 s; pause at once */
    if (!want) since = 0; else if (!since) since = now_ms();
    play = want && now_ms() - since >= 1000;
    if (play != g_rc_play) {
        player_cmd(play ? "resume" : "pause");
        lg("Radio: D3 vehicle %llx, station %s, radio %s -> player %s", (unsigned long long)veh,
           cur == g_base + RC_CLONE ? "Custom" : "other", on == 1 ? "on" : "off", play ? "resume" : "pause");
        g_rc_play = play;
    }
}
/* Color filter (PR #105, SoftCastleCode): rows 15 / 16 of the LEONIDA tab (runs/owntab TOG_ROWS) */
#define CFROW_TITLE_0 OWNTOG_TITLE_15
#define CFROW_VAL_0   OWNTOG_VAL_15
#define CFROW_TITLE_1 OWNTOG_TITLE_16
#define CFROW_VAL_1   OWNTOG_VAL_16
/* Color filter presets: row value = index, 0 = Off. hash = joaat of the game's timecycle modifier name */
/* own presets (CF_VARS, colorfilter.h): {var, value, value B} lists put on the host modifier */
#define CF_NV(a) (uint8_t)(sizeof a / sizeof a[0])
static const struct cf_prm CF_V_MEXICO[] = { {679, 1.0f, 0}, {680, 0.6f, 0}, {681, 0.2f, 0}, {654, 0.8f, 0} };
static const struct cf_prm CF_V_BLEACH[] = { {984, 1.0f, 1.0f}, {1003, 0.4f, 0}, {1007, 1.4f, 0} };
static const struct cf_prm CF_V_COLD[] = { {679, 0.5f, 0}, {680, 0.75f, 0}, {681, 1.0f, 0}, {654, 0.8f, 0} };
static const struct cf_prm CF_V_MATRIX[] = { {679, 0.6f, 0}, {680, 1.0f, 0}, {681, 0.6f, 0}, {984, 1.0f, 1.0f}, {1007, 1.2f, 0} };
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
/* Issue #206: in cutscenes the game turns the override slot on at 1.0 without touching the index (0x4D906F2) and off
   again (0x4D903E0 / 0x4D90440) at scene changes: our preset flashed at full strength, then went missing, until the
   next cf_tick (console, 2026-12-09: 2-5 frames each). gCFS (asm/cf_apply_own.asm) makes the game's own per-frame slot
   check apply CF_OWN_IDX at CF_OWN_STR while the slot is off or holds our index, so the game cannot change our preset
   between two ticks. Own block only: without it the filter works as before. */
#define CF_OWN_IDX 0xE8011F0u   /* i32: our preset's index while we apply it, else -1 */
#define CF_OWN_STR 0xE8011F4u   /* f32 */
static int g_cf_hook; static int32_t g_cf_oidx; static float g_cf_ostr;   /* hook: 0 not yet, 1 in, -1 not as expected */
static void cf_own_sync(int32_t idx, float s) {
    if (!g_own || g_cf_hook < 0) return;
    if (!g_cf_hook || idx != g_cf_oidx || s != g_cf_ostr) {             /* strength first, then the index */
        if (phys_rw(g_base + CF_OWN_STR, &s, 4, 1) || phys_rw(g_base + CF_OWN_IDX, &idx, 4, 1)) return;
        g_cf_oidx = idx; g_cf_ostr = s;
    }
    if (g_cf_hook) return;
    int st = lines_state(gCFS, 2);                                     /* S_DONE: left in by an earlier payload run */
    g_cf_hook = st == S_DONE || (st == S_ORIG && !lines_write(gCFS, 2, 1)) ? 1 : -1;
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
    if (g_cf_miss >= 3) { cf_step(&m, &g_cf, -1, 0.0f); if (g_cf_hook > 0) cf_own_sync(-1, 0.0f); return; }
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
            if (cf_adopt(&m, &g_cf, g_cf_idx, CF_N)) lg("Color filter: took back the filter left in the slot (modifier %d)", g_cf.idx);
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
        if (cf_host_set(&m, g_cf_hobj, CF_PRESETS[p].vars, CF_PRESETS[p].nvars)) { lg("Color filter: host not writable"); return; }
        g_cf_loaded = (int)p;
    }
    float want_s = (float)cf_strength(CF_PRESETS, CF_N, p, s) / 10.0f;
    int ev = cf_step(&m, &g_cf, p ? g_cf_idx[p] : -1, want_s);
    cf_own_sync(g_cf.mode == CF_APPLYING ? g_cf.idx : -1, want_s);
    if (ev == CF_EV_YIELD) lg("Color filter: the game uses the slot (modifier %d), stepping aside", g_cf.game_idx);
    else if (ev == CF_EV_RESUME) lg("Color filter: slot free again, filter back on");
    else if (ev == CF_EV_ERR) { if (!g_cf_err) lg("Color filter: override slot not readable / writable"); g_cf_err = 1; }
    else g_cf_err = 0;
}
/* ---- Rain fix (payload only, data writes, no cave). On 01.002.001 the seasons' shower and rain weather types and
   SHOWER never rain, though their rain modifier (type +0xC, timecycle var 0x1F4 = rain level) is set: a type rains only
   when its cloud record (type +0x28, one of the 0x170-byte records at [0xD796A18], count 0xD796A04) gives cloud cover,
   and these types point at records that give none (one of them is SUNNY's). Each type with a rain level above 0 on
   such a record gets a cloudy record: RAIN's for a level of 0.8 or more, OVERCAST's below (the types the base names
   RAIN and OVERCAST map to, table 0xD796A58). Only that pointer changes: the type's modifiers and rain level, the
   schedule and any pinned weather stay. The weather update reads the table every frame, so it shows within seconds.
   The loader 0x3C686C0 builds the table again at a session start (mode 8), so it is checked every 5 s. */
#define RF_RECS   0xD796A18u          /* ptr to the cloud records, stride 0x170; count u32 at W_ + 4 */
#define RF_REMAP  0xD796A54u          /* u32 count, ptr at +4: {u32 base name, u32 type name} */
#define RF_MAXT   512
#define RF_TRIES  24                  /* plans per table (2 min) before giving up until the table changes */
/* Cloud records without cloud cover (record +0 = name), measured live on records 17-24, the ones the rain types use:
   a2db479f (17: SUNNY 21, spring 76), 6c98f28e (18: CLOUDS 27, SHOWER 37, spring 75), 40ef5bd1 (19: spring 72, 79),
   591dc3da (22: 39, spring 73, 74, 77). */
static const uint32_t RF_DRY[] = { 0xA2DB479Fu, 0x6C98F28Eu, 0x40EF5BD1u, 0x591DC3DAu };
static uint64_t g_rf_key[4], g_rf_from[RF_MAXT], g_rf_to[RF_MAXT];
static uint32_t g_rf_name[RF_MAXT];
static uint16_t g_rf_type[RF_MAXT];
static int g_rf_n = -1, g_rf_tries, g_rf_logged, g_rf_total, g_rf_nokey, g_rf_badwr;
static int64_t g_rf_at;
static const char *g_rf_why = "";
static void rf_reset(void) {
    memset(g_rf_key, 0, sizeof g_rf_key);
    g_rf_n = -1; g_rf_tries = g_rf_logged = g_rf_total = g_rf_nokey = g_rf_badwr = 0; g_rf_at = 0;
}
/* rain level (var 0x1F4) of timecycle modifier h: 0 = no rain (no modifier name, or the modifier has no such var),
   -1 = not readable or not in the dictionary (yet). The game's reader 0x7C46960 first maps h through {from, to} pairs
   at 0xD797148 (count 0xD797168); that list is empty on 01.002.001, so it is not followed here. */
static float rf_rain(uint32_t h) {
    static uint8_t l[256 * 12];
    struct cf_mem m = { cf_prd, cf_pwr, NULL, g_base };
    struct { uint32_t a, n; uint64_t l; } hd;
    uint64_t mod = 0;
    if (!h) return 0;
    if (cf_mod_ptr(&m, h, &mod) || phys_rw(mod, &hd, sizeof hd, 0)) return -1;
    if (!hd.n) return 0;
    if (!hd.l || hd.n > 256 || phys_rw(hd.l, l, hd.n * 12, 0)) return -1;
    for (uint32_t i = 0; i < hd.n; i++) {
        uint32_t v; float f;
        memcpy(&v, l + i * 12, 4); memcpy(&f, l + i * 12 + 4, 4);
        if (v == 0x1F4) return f > 0 ? f : 0;
    }
    return 0;
}
static int rf_rec(uint64_t p, uint64_t rp, uint32_t nr) {   /* record index of pointer p, -1 if it is not one */
    uint64_t o = p - rp;
    return p >= rp && o < nr * 0x170ull && !(o % 0x170) ? (int)(o / 0x170) : -1;
}
/* {types, type count, records, record count}; -1 when not there (not loaded yet, or being built) */
static int rf_key(uint64_t k[4]) {
    uint32_t nt = 0, nr = 0; uint64_t tp = 0, rp = 0;
    if (phys_rw(g_base + W_, &nt, 4, 0) || phys_rw(g_base + W_ + 4, &nr, 4, 0) ||
        phys_rw(g_base + W_ + 0x38, &tp, 8, 0) || phys_rw(g_base + RF_RECS, &rp, 8, 0)) return -1;
    if (!tp || !rp || !nt || nt > RF_MAXT || !nr || nr > 64) return -1;
    k[0] = tp; k[1] = nt; k[2] = rp; k[3] = nr;
    return 0;
}
/* which types to move, from the table as it is now: count, or -1 (reason in g_rf_why) to try again */
static int rf_plan(uint64_t tp, uint32_t nt, uint64_t rp, uint32_t nr) {
    static uint8_t t[RF_MAXT * 0x38];
    static float lvl[RF_MAXT];
    uint8_t dry[64] = {0};
    uint32_t rn = 0, to_rain = 0, to_ovc = 0, pr[2], nm, h;
    uint64_t rt = 0, p;
    int rr = -1, ro = -1, n = 0;
    if (phys_rw(tp, t, nt * 0x38, 0)) { g_rf_why = "weather types not readable"; return -1; }
    for (uint32_t r = 0; r < nr; r++) {
        if (phys_rw(rp + r * 0x170ull, &h, 4, 0)) { g_rf_why = "cloud records not readable"; return -1; }
        for (int k = 0; k < (int)(sizeof RF_DRY / sizeof RF_DRY[0]); k++) if (h == RF_DRY[k]) dry[r] = 1;
    }
    if (phys_rw(g_base + RF_REMAP, &rn, 4, 0) || phys_rw(g_base + RF_REMAP + 4, &rt, 8, 0) || !rt || rn > 64) {
        g_rf_why = "weather name table not readable"; return -1;
    }
    for (uint32_t i = 0; i < rn; i++) {
        if (phys_rw(rt + i * 8ull, pr, 8, 0)) { g_rf_why = "weather name table not readable"; return -1; }
        if (pr[0] == joaat_l("rain")) to_rain = pr[1];
        if (pr[0] == joaat_l("overcast")) to_ovc = pr[1];
    }
    for (uint32_t i = 0; i < nt; i++) {
        memcpy(&nm, t + i * 0x38, 4); memcpy(&p, t + i * 0x38 + 0x28, 8);
        if (to_rain && nm == to_rain) rr = rf_rec(p, rp, nr);
        if (to_ovc && nm == to_ovc) ro = rf_rec(p, rp, nr);
    }
    if (rr < 0 || ro < 0 || dry[rr] || dry[ro]) { g_rf_why = "RAIN / OVERCAST cloud record not found"; return -1; }
    for (uint32_t i = 0; i < nt; i++) {
        memcpy(&nm, t + i * 0x38, 4); memcpy(&h, t + i * 0x38 + 0xC, 4); memcpy(&p, t + i * 0x38 + 0x28, 8);
        int r = rf_rec(p, rp, nr);
        if (r < 0 || !dry[r]) continue;
        float lv = rf_rain(h);
        if (lv < 0) { g_rf_why = "a rain modifier is not readable yet"; return -1; }
        if (lv == 0) continue;                   /* no rain level: sunny, clouds, fog stay as they are */
        g_rf_type[n] = (uint16_t)i; g_rf_name[n] = nm; g_rf_from[n] = p; lvl[n] = lv;
        g_rf_to[n] = rp + (uint64_t)(lv >= 0.8f ? rr : ro) * 0x170;
        n++;
    }
    if (!g_rf_logged) {                          /* the first plan of this game launch, in full */
        for (int i = 0; i < n; i++)
            lg("Rain fix: type %u (%08x) rain %.2f: cloud record %d -> %d", g_rf_type[i], g_rf_name[i], (double)lvl[i],
               rf_rec(g_rf_from[i], rp, nr), rf_rec(g_rf_to[i], rp, nr));
        lg("Rain fix: %d weather types to change (RAIN record %d, OVERCAST record %d)", n, rr, ro);
        g_rf_logged = 1;
    }
    return n;
}
static void rain_tick(void) {
    int gi = cfg_index("Rain fix");
    /* g_own_pending without a try yet: the game has not finished starting (own_tick waits for the modifier table to
       settle). The Rain fix does not use the own block, so it does not wait for its retries. */
    if (gi < 0 || !g_on[gi] || !g_base || (g_own_pending && !g_own_tries) || now_ms() < g_rf_at) return;
    g_rf_at = now_ms() + 5000;
    uint64_t key[4], now[4];
    if (rf_key(key)) {
        if (!g_rf_nokey) lg("Rain fix: no weather table (not loaded yet, or being built): waiting");
        g_rf_nokey = 1; memset(g_rf_key, 0, sizeof g_rf_key); g_rf_n = -1;
        return;
    }
    g_rf_nokey = 0;
    if (memcmp(key, g_rf_key, sizeof key)) {     /* new table: the same on the next check before anything is done */
        memcpy(g_rf_key, key, sizeof key); g_rf_n = -1; g_rf_tries = 0; g_rf_badwr = 0;
        return;
    }
    if (g_rf_n < 0) {
        if (g_rf_tries >= RF_TRIES) return;
        if ((g_rf_n = rf_plan(key[0], (uint32_t)key[1], key[2], (uint32_t)key[3])) < 0) {
            if (++g_rf_tries == 1) lg("Rain fix: not ready (%s), trying again", g_rf_why);
            if (g_rf_tries == RF_TRIES) lg("Rain fix: gave up (%s); again when the weather table changes", g_rf_why);
            return;
        }
    }
    if (rf_key(now) || memcmp(now, key, sizeof now)) { memset(g_rf_key, 0, sizeof g_rf_key); g_rf_n = -1; return; }
    int w = 0, bad = 0;
    for (int i = 0; i < g_rf_n; i++) {
        uint8_t e[0x30]; uint32_t nm; uint64_t cur, chk = 0, a = key[0] + g_rf_type[i] * 0x38ull;
        if (phys_rw(a, e, sizeof e, 0)) { bad++; continue; }
        memcpy(&nm, e, 4); memcpy(&cur, e + 0x28, 8);
        if (nm != g_rf_name[i]) {                /* the types moved under the plan: plan again on the next check */
            lg("Rain fix: type %d is no longer %08x, planning again", g_rf_type[i], g_rf_name[i]);
            g_rf_n = -1;
            break;
        }
        if (cur != g_rf_from[i]) continue;       /* already cloudy (written before, or by the game) */
        if (phys_rw(a + 0x28, &g_rf_to[i], 8, 1) || phys_rw(a + 0x28, &chk, 8, 0) || chk != g_rf_to[i]) { bad++; continue; }
        w++;
    }
    if (bad && !g_rf_badwr) lg("Rain fix: %d type reads / writes FAILED", bad);
    if (bad) g_rf_badwr = 1;
    if (!w) return;
    if (g_rf_total) lg("Rain fix: weather types loaded again, %d written again", w);
    else lg("Rain fix: %d weather types now rain (cloud record changed)", w);
    g_rf_total += w;
}
/* ---- Weather fix, payload part: weather locks the game leaves behind (ported from gta6weather v1.1.0, our GPL-3.0
   payload, src/weather.c; proven there on the console 2026-11-28 / 11-29). VI-Patch's 3.3 cave picks the season, but it
   stays idle while anything holds the weather, and two holds can outlive their owner:
   - Timed hold: 0xD796D48 = end time of a scripted weather override, game time in seconds since 1970 (0x14EEE66
     writes it, 0x151F8A6 compares it). The game zeroes it once that time has passed; the clean-up (0x151FA09) does not
     always run. An expired hold is cleared the same way (seen live 2026-11-29).
   - Pinned type: 0xD796D4C = weather type a script pinned, -1 none. Some scripts never release it (a clear sky held in
     free roam with no mission, 2026-11-28). GTA never saves during a mission, so a pin is released (-1, as the game's
     script clean-up 0x6AC7289 does) only when it is still on WF_SAVE_GRACE game minutes after a save (sdimg_SAVEDATASARC*
     mtime), or after a whole in-game day of running clock. Menus and some activities stop the clock: that time does
     not count.
   Never while a transition runs (0xD796D30 >= 0) or a timed hold is on, and never while the LEONIDA tab's Weather row
   is set: that pin is the player's choice (wx_tick asks for it again every 2 s). A clock jump (save load, time skip,
   the Time row) restarts the count. Polled every 3 s, only while the Weather fix cave is in place.
   Scripts win: when a script pins the type we released again within an in-game day, that pin is the script's intent,
   not a leftover, so it is left alone (logged once, no notification) until it goes away or changes, or until it has
   been on for a whole in-game day of running clock itself: then it is released like any stale pin (the save rule does
   not apply to it), and a later pin of that type is counted as a new pin. A clock jump forgets the released type, so a
   loaded older save or a time skip never makes a pin "a re-pin".
   Known limit: a mission that pins the same type as a leftover pin with no transition between them cannot be told
   apart from the leftover, so it can be released WF_SAVE_GRACE game minutes after the save that came before it. */
#define WF_CLOCK     0xDCEC6D0u      /* {weekday, day, month 0-11, year, hour, minute, second, ms} i32 */
#define WF_DAYOFS    0xD796CC0u      /* i32 day offset (+ float) */
#define WF_TARGET    0xD796D30u      /* weather type a scripted transition heads for, -1 none */
#define WF_HOLD      0xD796D48u      /* end time of a scripted override, 0 none */
#define WF_PINNED    0xD796D4Cu      /* weather type a script pinned, -1 none (= W_ + 0x34C) */
#define WF_JUMP      15              /* more game minutes than this between two polls: a save load or a time skip */
#define WF_STALE     (24 * 60)       /* a whole in-game day (about 50 min of free roam) */
#define WF_SAVE_GRACE 10             /* game minutes after a save, for mission clean-up to finish */
struct wf_clock { int32_t weekday, day, month, year, hour, minute, second, ms; };
static int g_wf_have; static int64_t g_wf_at, g_wf_last_min, g_wf_pin_since, g_wf_saved_at, g_wf_last_save; static int32_t g_wf_pin;
static int32_t g_wf_rel_type, g_wf_keep;   /* type we released last (and when), a re-pin of it we leave alone; -1 none */
static int64_t g_wf_rel_min, g_wf_keep_since;   /* game minute of the release, and of the keep */
static int g_wf_logged;                    /* bit 1: no /user/home, bit 2: hold clear failed (once per game) */
static void wf_reset(void) {
    g_wf_have = 0; g_wf_at = 0; g_wf_pin = -1; g_wf_saved_at = -1; g_wf_last_save = -1;
    g_wf_rel_type = -1; g_wf_keep = -1; g_wf_rel_min = 0; g_wf_keep_since = 0; g_wf_logged = 0;
}
static int wf_valid(const struct wf_clock *c) {
    return c->month >= 0 && c->month < 12 && c->day >= 1 && c->day <= 31 && c->hour >= 0 && c->hour < 24 &&
           c->minute >= 0 && c->minute < 60 && c->year > 1900 && c->year < 2600;
}
static int64_t wf_seconds(const struct wf_clock *c, int32_t day_offset) {   /* game time, seconds since 1970 */
    int64_t y = c->year - (c->month < 2), m = c->month + 1, era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400, doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + c->day - 1;
    int64_t days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468 + day_offset;
    return days * 86400 + c->hour * 3600 + c->minute * 60 + c->second;
}
/* game minutes since 1970 from the real calendar, so the step from the last day of any month or year to the next
   day is one day, never a jump */
static int64_t wf_minutes(const struct wf_clock *c) { return (wf_seconds(c, 0) - c->second) / 60; }
static int64_t wf_latest_save(void) {   /* newest sdimg_SAVEDATASARC* mtime across all users, 0 if none */
    int64_t newest = 0;
    DIR *home = opendir("/user/home");
    if (!home) {
        if (!(g_wf_logged & 1)) lg("Weather fix: /user/home cannot be read, so saves are not seen (only the whole-day rule)");
        g_wf_logged |= 1;
        return 0;
    }
    for (struct dirent *u; (u = readdir(home));) {
        char dir[160], path[320];
        if (u->d_name[0] == '.') continue;
        snprintf(dir, sizeof dir, "/user/home/%s/savedata_prospero/" TITLE, u->d_name);
        DIR *d = opendir(dir);
        if (!d) continue;
        for (struct dirent *e; (e = readdir(d));) {
            struct stat st;
            if (strncmp(e->d_name, "sdimg_SAVEDATASARC", 18)) continue;
            snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
            if (!stat(path, &st) && st.st_mtime > newest) newest = st.st_mtime;
        }
        closedir(d);
    }
    closedir(home);
    return newest;
}
/* writes -1 to the pinned type and reads it back; 0 on success */
static int wf_release(const struct wf_clock *c, int32_t pinned, const char *why, int64_t minutes) {
    int32_t none = -1, chk = 0;
    if (phys_rw(g_base + WF_PINNED, &none, 4, 1) || phys_rw(g_base + WF_PINNED, &chk, 4, 0) || chk != -1) {
        lg("Weather fix: releasing pinned weather type %d failed", pinned); g_wf_at = now_ms() + 60000; return -1;
    }
    lg("Weather fix: %d-%02d-%02d %02d:%02d: released weather type %d (%s), pinned for %lld in-game minutes", c->year,
       c->month + 1, c->day, c->hour, c->minute, pinned, why, (long long)minutes);
    notify("Weather fix: released a weather lock a script left behind");
    return 0;
}
static void wf_tick(void) {
    int gi = cfg_index("Weather fix");
    if (gi < 0 || !g_on[gi] || !g_base || now_ms() < g_wf_at) return;
    g_wf_at = now_ms() + 3000;
    if (!code_is(0x151bf25u, "e9d6e4a407cccc")) return;   /* the Weather fix 3.3 cave is not in place */
    struct wf_clock c;
    int32_t pinned, target, hold, dofs;
    if (phys_rw(g_base + WF_CLOCK, &c, sizeof c, 0) || !wf_valid(&c) || phys_rw(g_base + WF_PINNED, &pinned, 4, 0) ||
        phys_rw(g_base + WF_TARGET, &target, 4, 0) || phys_rw(g_base + WF_HOLD, &hold, 4, 0) ||
        phys_rw(g_base + WF_DAYOFS, &dofs, 4, 0)) return;
    if (hold > 0 && hold < wf_seconds(&c, dofs)) {          /* expired timed hold: clear it as the game's clean-up would */
        int32_t zero = 0, chk = -1;
        if (!phys_rw(g_base + WF_HOLD, &zero, 4, 1) && !phys_rw(g_base + WF_HOLD, &chk, 4, 0) && !chk) {
            lg("Weather fix: %d-%02d-%02d %02d:%02d: cleared an expired weather hold", c.year, c.month + 1, c.day, c.hour, c.minute);
            hold = 0;
        } else if (!(g_wf_logged & 2)) {
            lg("Weather fix: clearing an expired weather hold failed (rc or read-back %d)", chk); g_wf_logged |= 2;
        }
    }
    int64_t min = wf_minutes(&c);
    int jumped = g_wf_have && (min < g_wf_last_min || min - g_wf_last_min > WF_JUMP);
    g_wf_have = 1; g_wf_last_min = min;
    if (jumped) { g_wf_rel_type = -1; g_wf_keep = -1; }     /* a load or skip: our last release says nothing about now */
    int64_t save = wf_latest_save();
    int saved = g_wf_last_save >= 0 && save > g_wf_last_save;   /* the first poll only sets the baseline */
    if (save > g_wf_last_save) g_wf_last_save = save;
    if (pinned < 0 || target >= 0 || hold != 0 || g_wx_last) { g_wf_pin = -1; g_wf_keep = -1; return; }   /* nothing pinned, held, or our row's pin */
    if (pinned == g_wf_keep) {                               /* a script's re-pin we leave alone, for one in-game day */
        if (min - g_wf_keep_since < WF_STALE) return;
        if (!wf_release(&c, pinned, "kept re-pin on for a whole in-game day", min - g_wf_keep_since)) {
            g_wf_keep = -1; g_wf_pin = -1; g_wf_rel_type = -1;   /* the next pin of it is a new pin, not a re-pin */
        }
        return;
    }
    g_wf_keep = -1;
    if (pinned == g_wf_rel_type && min >= g_wf_rel_min && min - g_wf_rel_min < WF_STALE) {   /* again within a day of our release */
        lg("Weather fix: %d-%02d-%02d %02d:%02d: a script pinned weather type %d again after it was released: kept", c.year,
           c.month + 1, c.day, c.hour, c.minute, pinned);
        g_wf_keep = pinned; g_wf_keep_since = min; g_wf_pin = -1;
        return;
    }
    if (pinned != g_wf_pin || jumped) {                      /* a new pin (or a load / skip): start counting */
        g_wf_pin = pinned; g_wf_pin_since = min; g_wf_saved_at = saved && !jumped ? min : -1;
        return;
    }
    if (saved) g_wf_saved_at = min;                          /* a save while this pin is on: no mission owns it */
    const char *why = g_wf_saved_at >= 0 && min - g_wf_saved_at >= WF_SAVE_GRACE ? "still on after a save"
                    : min - g_wf_pin_since >= WF_STALE ? "on for a whole in-game day" : NULL;
    if (!why || wf_release(&c, pinned, why, min - g_wf_pin_since)) return;
    g_wf_pin = -1; g_wf_rel_type = pinned; g_wf_rel_min = min;
}
static void rows_tick(void) {
    vip_rows_tick(code_is(0x151bf25u, "e9d6e4a407cccc"));   /* Weather fix 3.3 site in place */
    tog_tick();
    uw_tick();
    mb_tick();
    hz_tick();
    fc_tick();
    gy_tick();
    rc_tick();
}
/* ---- Smooth steering (gSS, asm/smooth_steer.asm). PS Patch System's XML build of the same patch hooks the same site
   (e9027cb500) into its own cave at 0x8F6A940, with its state at 0xE7C5F00. When that hook is in and its cave and state
   are as the XML wrote them, the patch already works and is left alone. Other mods use those bytes too (gta6-blinker
   the cave, gta6-carnames the state: the XML then steers stock or jumps into foreign code); then the hook is pointed
   at our own copy instead. */
#define SS_XML_HOOK  "e9027cb500"
#define SS_XML_CAVE  0x8F6A940u      /* caves:ignore: the XML build's cave, only read */
#define SS_XML_STATE 0xE7C5F00u      /* caves:ignore: the XML build's state, only read */
static const char SS_XML_CAVE_HEX[] =   /* Diner0l's PPSA38500_car_smooth_control.xml, 312 B */
    "c5781343389c5051525648c7c03036460e4839c30f85ec00000048c7c6005fbc0e837e04000f85db00000048c7c0b0bc0d0e488b004885c0"
    "0f84c80000008b889c00000089ca81e200003e0081fa000006000f85ae00000081e1ffff010048c7c24cce0e0e0faf0a83c147488b420c48"
    "85c00f848e0000000fb70c4881f9ffff00000f847e000000488b521c4885d27475480faf8a7804000048038a700400004885c974618b5110"
    "488b81a8080000f6c220750d488b81f80800000fbae20b73454885c074408a503080e2fe80fa0275354883ec40c57e7f3424c57e7f7c2420"
    "8b0685c07505b8cdcccc3e488d4b38e81c000000ff4608c57e6f3424c57e6f7c24204883c4405e5a59589de9ee824affc5796ef8b8000080"
    "3fc5796ef0c4410a5cf7c50a5931c50a5931c4410a58f7c50a5931c57a1131c3";
static char g_ss_why[160];
/* 0 = no XML hook at the site, 1 = the XML copy is in and intact, -1 = its hook is in but its cave or state is not
   (g_ss_why says what) */
static int ss_xml(void) {
    static uint8_t want[312], cur[312];
    uint32_t st[2]; float a;
    if (!code_is(gSS[1].rva, SS_XML_HOOK)) return 0;
    hexb(SS_XML_CAVE_HEX, want, sizeof want);
    if (phys_rw(g_base + SS_XML_CAVE, cur, sizeof cur, 0) || memcmp(cur, want, sizeof cur)) {
        snprintf(g_ss_why, sizeof g_ss_why, "its cave at rva %x holds other bytes (another mod, or another build of the XML)", SS_XML_CAVE); return -1;
    }
    if (phys_rw(g_base + SS_XML_STATE, st, sizeof st, 0)) { snprintf(g_ss_why, sizeof g_ss_why, "its state is not readable"); return -1; }
    memcpy(&a, &st[0], 4);
    if (st[1] || (st[0] && !(a > 0.0f && a <= 1.0f))) {   /* +4 non-zero = the XML cave does nothing; +0 not a share */
        snprintf(g_ss_why, sizeof g_ss_why, "its state at rva %x holds %08x %08x (another mod's data)", SS_XML_STATE, st[0], st[1]);
        return -1;
    }
    return 1;
}
/* cave first (read back), then the 5-byte hook over the stick store (over_xml: over the XML's hook), which the pad
   thread runs every frame: written with the game's threads stopped and read back; on a failed write the bytes that
   were there go back. 0 = in */
static int ss_apply(int over_xml) {
    uint8_t j[5], o[5], c[5];
    if (lines_write(&gSS[0], 1, 1)) { lg("Smooth steering: cave write at rva %x FAILED", gSS[0].rva); return -1; }
    hexb(gSS[1].new_, j, 5); hexb(over_xml ? SS_XML_HOOK : gSS[1].orig, o, 5);
    if (own_site_write(g_pid, g_base + gSS[1].rva, j, 5) || phys_rw(g_base + gSS[1].rva, c, 5, 0) || memcmp(c, j, 5)) {
        if (g_own_gone) { lg("Smooth steering: the game closed during the hook write"); return -1; }
        int back = !own_site_write(g_pid, g_base + gSS[1].rva, o, 5);
        lg("Smooth steering: hook write at rva %x FAILED (earlier bytes %s)", gSS[1].rva, back ? "put back" : "NOT put back");
        return -1;
    }
    return 0;
}
#include "cash.h"   /* ATM cash steps: ca_apply (own_tick), ca_tick / ca_fast (game_loop) */
/* ------------------------------------------------------------ resident loop: fov.txt, with or without the game */
/* once a second: read fov.txt and (game running + cave present) write a new value */
/* once a second while the game runs: make the own memory block once the game has finished starting (timecycle modifier
   table filled and the same count two seconds running), then apply the enabled patches that live in it. A try that
   did not finish (OWN_LATER) is made again with a backoff while the game runs; everything that uses the block waits
   (g_own_pending) and comes up when it is made. Only after the last try do those mods go off, with one notification. */
static int g_own_last_n = -1;                           /* own_tick: modifier count at the last check (reset per game) */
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
    int ng = sizeof GROUPS / sizeof GROUPS[0], ok = 0, bad = 0;
    for (int i = 0; i < ng; i++) {
        const struct pgroup *g = &GROUPS[i];
        if (own_gone(g_pid)) return;                    /* game closed: never write through its page tables */
        if (!g_on[i] || !in_own(g)) continue;
        if (g->l == gCA) {
            int r = g_own ? ca_apply() : -1;
            if (g_own_gone) return;
            if (r == 2) { lg("%s: HQ Cash Control has the pad hook in this game: left to it", g->name); continue; }
            if (r < 0) { lg("%s: SKIPPED (own memory block %s)", g->name, g_own ? "there" : "not made"); bad++; continue; }
            g_ca.on = 1;
            lg(r ? "%s: already in place (own memory block)" : "%s: applied (own memory block)", g->name);
            ok += !r;
            continue;
        }
        int ssx = g->l == gSS ? ss_xml() : 0;
        if (ssx > 0) { lg("%s: already in place (PS Patch System's XML copy): left as it is", g->name); continue; }
        if (ssx < 0) lg("%s: PS Patch System's XML hook is in, but %s: our own copy goes in its place", g->name, g_ss_why);
        int st = !g_own ? S_FAIL : g->l == gSN ? sn_state() : ssx < 0 ? lines_state(gSS, 1) : group_state(g_base, g);
        if (ssx < 0 && st == S_DONE) st = S_ORIG;     /* only our cave was checked (ours already): the hook still goes in */
        if (st == S_DONE) {
            lg("%s: already in place (own memory block)", g->name);
            if (g->l == gSN) {                           /* payload restarted mid-game: follow store.txt again */
                store_text_write();
                phys_rw(g_base + ST_COUNT, &g_store_count, 4, 0);   /* boxes already shown: no stale "shown" line */
            }
            continue;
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
        if (st != S_ORIG || (g->l == gSS ? ss_apply(ssx < 0) : apply_group(g_base, g))) { lg("%s: SKIPPED (own memory block %s, state %d)", g->name, g_own ? "there" : "not made", st); bad++; continue; }
        lg("%s: applied (own memory block)", g->name); ok++;
    }
    if (ok) memset(g_tog_last, 0xff, sizeof g_tog_last);   /* LEONIDA rows show the new state (Gyro Aim row: on) */
    if (!g_own) notify("own memory block failed (see payload.log): the mods that use it are off this game.");
    else if (bad) notify("%d patches could not be added (see payload.log)", bad);
}
static void fov_tick(void) {
    int t, p;
    fpfov_tick();                            /* LEONIDA > Camera > First Person FOV row -> g_fp_pct (100 = Off) */
    store_tick();                            /* Offline Store notice: store.txt edits, log */
    fov_read(&t, &p);
    if (g_game) rows_tick();
    /* third-person FOV menu row removed (user 2026-11-29: value not stable); third person follows fov.txt only */
    if (!g_game || !g_cave || (t == g_mem_t && p == g_mem_p)) return;
    int first = !g_mem_t, tch = t != g_mem_t;
    if (!fov_write(t, p)) {
        if (!first && tch) notify("FOV %d%%", t);   /* fov.txt edit while playing (the FP row notifies itself) */
        lg("FOV: third person %d%%, first person %d%%", t, p);
    } else { g_mem_t = t; g_mem_p = p; }                           /* failed: do not retry every second */
}
/* game running: follow fov.txt until the game closes. The view cave is checked every 5 s; values are
   written only while the FOV group bytes are exactly ours (our group, or the XML FOV / Ultrawide v0.4 entries).
   Any other content there (e.g. the v1 slider test cave) = nothing is written. */
static void game_loop(pid_t pid, uint64_t base, const struct pgroup *fovg) {
    int64_t cave_at = 0;
    g_pid = pid; g_base = base; g_game = 1; g_cave = 0; g_mem_t = g_mem_p = 0; g_own_last = 0xffffffffu; memset(g_tog_last, 0xff, sizeof g_tog_last); g_uw_last = -1; g_mb_on = -1; g_mb_saved = 0; g_hz_state = 0; g_hz_nre = 0; g_pad_state = 0; g_hz_arms = 0; g_rows_reset = 0; g_wx_last = 0; g_td_last = 0; g_sn_last = 0; g_fc_init = 0; g_gy_init = 0;
    g_gyr_last = -1; g_fpfov_last = -1; g_rv_last = -1;   /* new game: the rows start empty, put the saved values back */
    g_rc_state = 0; g_rc_stable = 0; g_rc_obj = 0; g_rc_play = 0; g_rc_cap = 0; g_ri = 0; g_ri_target = 0xFFFF; g_ri_st = 0; g_ri_tries = 0; g_ri_fail_obj = 0; g_ri_fail_count = 0; g_ri_fail_wheel = 0; g_lw_prev = 0; g_lw_prev_veh = 0; g_lw_prev_open = 0; g_lw_n = 0; g_lw_logged = 0; g_kl_logged = 0; g_kl_fixes = 0; g_kl_other_wheel = 0; g_kp_logged = 0; g_kp_repairs = 0; g_rw_seen = 0; g_rw_mm_since = 0; g_rw_cb = 0; g_rw_note = 0; g_rw_entry = -1; g_ri_blank = 0; g_ri_stay = 0; g_lbl_obj = 0; g_lbl_orig = 0; g_lbl_last[0] = 0; g_lbl_pre = 0; g_lbl_on = 0; g_lbl_good = 0; g_lbl_lost = 0; g_lbl_rearms = 0; g_lbl_bad = 0; g_lbl_blips = 0; g_lbl_calls = 0; g_lbl_rearm_t = 0; g_lbl_live_t = 0; g_lbl_ran_t = 0; g_lbl_seen_t = 0; g_ic = 0; g_ic_tex = 0; g_ic_orig = 0; g_ic_slot = 0; g_ic_img = 0; g_ri_iconkey = 0; g_ip = 0; g_fic_n = 1; g_fic_i = 0; g_fold = 0; g_ip_pinned = 0; memset(g_fic_tex, 0, sizeof g_fic_tex); memset(g_fic_img, 0, sizeof g_fic_img); memset(g_fic_ui, 0, sizeof g_fic_ui);
    g_fic_loaded = 0; memset(g_fic_name, 0, sizeof g_fic_name);   /* names from this game's folders.txt only */
    g_ic_wait = 0; g_ic_retries = 0;
    lv_reset(); memset(g_rbm, 0, sizeof g_rbm); g_rbm_dirty = 1; g_lv_mute = 0xFFFF; g_lv_blankhop = 0;
    cf_reset();
    rf_reset();
    wf_reset();
    ca_reset();
    for (;;) {
        int64_t t0 = now_ms();
        if (find_gta() != g_pid) break;
        if (fovg && t0 >= cave_at) {
            cave_at = t0 + 5000;
            int c = group_state(g_base, fovg) == S_DONE;
            if (c != g_cave) lg(c ? "FOV: view cave present, following " FOVCFG : "FOV: view cave not present, nothing is written");
            g_cave = c;
        }
        own_tick();
        if (g_own_gone) break;                         /* the set-up saw the game close: no tick may walk its page tables */
        rain_tick();
        wf_tick();
        fov_tick();
        int alive = 1;
        int64_t fast_at = now_ms() + 250, cf_at = 0, pad_at = 0;
        for (int64_t wait; (wait = t0 + 1000 - now_ms()) > 0;) {   /* pad every 50 ms, Color filter every 100 ms, rc_fast every 250 ms */
            int nap = g_ca.drive ? 4 : 50;                         /* ATM picker open: ca_fast every 4 ms */
            usleep((useconds_t)(wait < nap ? wait : nap) * 1000);
            if (proc_cr3(g_pid) != g_cr3) { alive = 0; break; }   /* game gone: never walk its freed page tables */
            ca_fast();
            if (g_ca.drive && now_ms() < pad_at) continue;         /* the 50 ms ticks keep their own clock */
            pad_at = now_ms() + 50;
            ca_tick();
            radvol_tick();   /* LEONIDA > Experimental > Radio Volume row -> player "vol N": every 50 ms, so quick presses come one step at a time (#278) */
            rc_pad();
            if (g_game && g_rc_state == 2 && g_ri == 1) ri_label();   /* new song text within 50 ms (was 250 ms) */
            lv_tick();
            if (now_ms() >= cf_at) { cf_at = now_ms() + 100; cf_tick(); }
            if (now_ms() >= fast_at) { fast_at = now_ms() + 250; rc_fast(); }
        }
        if (!alive) break;
    }
    g_game = g_cave = 0; g_mem_t = g_mem_p = 0; g_own = g_own_pending = g_own_tries = g_own_mapped = g_own_claimed = g_own_gone = 0;
    if (g_rc_play) { player_cmd("pause"); g_rc_play = 0; lg("Radio: game closed while Custom played: player pause"); }
    lg("GTA VI closed: waiting for the next launch");
}
/* game not running: wait for it (checked every 20 ms, as before, so Skip intro logos is in time) */
static pid_t wait_game(void) {
    int64_t next = 0;
    for (;;) {
        pid_t pid = find_gta();
        if (pid > 0) return pid;
        if (now_ms() >= next) { next = now_ms() + 1000; fov_tick(); }
        usleep(20000);
    }
}

/* LEONIDA tab write guard. The tab's tables (row records, string pool, lists: g_names lines between TAB_LO and TAB_HI)
   live in the zero tail of the read-only segment, 0x9EC8EC0-0x9ECC000. Other mods use that tail too: LPZ-Framegen
   (v1.3.2+) writes a blob there and checks for zero-or-its-own first. We do the same: every byte from the first to the
   last tab line (gaps included: a zero there can be a list's end) must be zero or the byte our tables put there.
   Anything else = another mod came first: the tab (the whole "Unlock hidden settings" group, which cannot run without
   its tables) is left out, logged with the first foreign byte, and one notification says so.
   0x9EC9F00-0x9EC9F18 (asm/fov.asm's D: the letterbox factor and the presets an XML "FOV" entry writes) sits in a gap
   of the tables and is ours whatever it holds.
   Checked only before writing: tables already fully in place stay "already in place", even if another mod later
   put data into a zero gap between them.
   tab_area: 0 = empty or ours, 1 = foreign (first foreign rva and byte in *at, *byte), 2 = foreign but the row
   records carry the tab's own signature (feedc8f2feedc8f2) where ours start: VI-Patch's tab or an older Leonida
   Enhanced one (payload swapped mid-game, or the XML "Unlock hidden settings"), -1 = not readable (yet). */
#define FOV_D_LO 0x9EC9F00u
#define FOV_D_HI 0x9EC9F18u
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
    static const uint8_t SIG[8] = { 0xfe, 0xed, 0xc8, 0xf2, 0xfe, 0xed, 0xc8, 0xf2 };   /* row record start */
    for (uint32_t a = lo; a < hi; a++) {
        uint8_t c = cur[a - TAB_LO];
        if (a >= FOV_D_LO && a < FOV_D_HI) continue;
        if (c && c != want[a - TAB_LO]) {
            int recs = 0, sig = 0;
            *at = a; *byte = c;
            for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++) {
                const struct pline *l = &g_names[i];
                if (l->rva < TAB_LO || l->rva + l->n > TAB_HI || l->n < 8 || memcmp(want + (l->rva - TAB_LO), SIG, 8)) continue;
                recs++; sig += !memcmp(cur + (l->rva - TAB_LO), SIG, 8);
            }
            return recs && sig * 2 >= recs ? 2 : 1;   /* most of our row records already there: a tab, not another mod */
        }
    }
    return 0;
}
static int g_tab_noted;   /* the "tab left out" notification: once per payload run */
/* The text lookup site CAP_SITE (one of the tab's lines) is the payload names jump, except while the radio borrows it:
   the one-shot name capture (CAP_SITE_NEW) or the icon hook (jump to RI_ICONHOOK). A payload killed in that window
   (restart, Payload Manager) leaves the borrowed jump in the game: the tab then read as "not originals" (60 s wait,
   tab skipped) and the radio found the site taken (no name capture, The Vault icon; console test 1, 2026-12-17). The
   run that borrowed it is gone, so the site goes back to the names jump before anything is checked. Only these two
   exact jumps of ours are touched; the caves they point to stay as they are. */
static void names_site_reset(uint64_t base) {
    uint8_t site[8], icon[8] = { 0xe9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
    int32_t rel = (int32_t)(RI_ICONHOOK - (CAP_SITE + 5)); memcpy(icon + 1, &rel, 4);
    if (phys_rw(base + CAP_SITE, site, 8, 0)) { lg("Radio: text lookup site %x not readable: not checked for an earlier run's jump", CAP_SITE); return; }
    const char *what = !memcmp(site, CAP_SITE_NEW, 8) ? "name capture" : !memcmp(site, icon, 8) ? "icon hook" : NULL;
    if (!what) return;
    int r = phys_rw(base + CAP_SITE, (void *)CAP_SITE_PAY, 8, 1);
    lg("Radio: an earlier run's %s was still on the text lookup site: back to the names jump rc %d", what, r);
}

/* patch the game that just started (or was already running); returns its eboot base, 0 = not reachable */
static uint64_t patch_game(pid_t pid, int n) {
    uint64_t base = 0;
    for (int i = 0; i < 4000 && !(base = eboot_base(pid)); i++) usleep(5000);
    for (int i = 0; i < 1000 && !(g_cr3 = proc_cr3(pid)); i++) usleep(10000);
    lg("GTA pid %d base 0x%llx cr3 %llx", pid, (unsigned long long)base, (unsigned long long)g_cr3);
    if (!base || !g_cr3) { notify("could not reach the game"); return 0; }
    /* own memory block: made later by own_tick, always (Gyro aim can be switched on live from its row, Color filter's
       own presets use it); patches that live in it are applied then */
    g_own = 0; g_own_pending = 1; g_own_tries = g_own_mapped = g_own_claimed = g_own_gone = 0; g_own_last_n = -1;
    names_site_reset(base);

    int ok = 0, already = 0, skipped = 0, later = 0;
    int st[48], xi = -1, xr = 0;   /* Close game fix: its group index once written in the wait below, apply result */
    int64_t xage = 0;              /* and the game's age then */
    /* wait until the code is loaded: every group either original or already patched (max 60 s). In a game that was
       already running its code is loaded, so a mixed group will stay mixed: 2 s, then on (it is skipped below).
       The Close game fix is written inside this wait, the moment its byte reads original: it must be in before the
       game's save test mount (about 8 s after launch; console test 1, CE-108255-1 at Close Game), so no other group,
       mixed or not yet loaded, may hold it up. */
    int64_t w0 = now_ms(), mixed_since = -1;
    while (now_ms() - w0 < 60000) {
        int fail = 0, mixed = 0;
        for (int i = 0; i < n; i++) {
            if (!g_on[i] || (in_own(&GROUPS[i]) && !g_own)) continue;
            st[i] = group_state(base, &GROUPS[i]);
            if (GROUPS[i].l == gX && st[i] == S_ORIG && xi < 0) {
                xi = i; xr = apply_group(base, &GROUPS[i]); xage = gta_age_ms();
                if (!xr) { st[i] = S_DONE; lg("%s: applied, first (%lld ms after GTA started)", GROUPS[i].name, (long long)xage); }
            }
            if (GROUPS[i].l == g_names && st[i] == S_MIXED && tab_area(base, &(uint32_t){0}, &(uint8_t){0}) > 0) continue;   /* another mod's or an older tab: skipped below, no wait */
            fail |= st[i] == S_FAIL; mixed |= st[i] == S_MIXED;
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
        if (i == xi) {                    /* Close game fix, written in the wait above */
            if (xr) { skipped++; continue; }
            ok++;
            if (xage >= GTA_SAVE_MOUNT_MS) {   /* console test 1, launch B: CE-108255-1 at Close Game */
                lg("%s: came late. The game mounts its save test slot about 8 s after it starts; mounted before this byte"
                   " changed, the slot's update stays open and blocks the suspend at Close Game (SYSTEM_SUSPEND_BLOCK_TIMEOUT,"
                   " CE-108255-1). Save before closing; the next GTA start is covered.", g->name);
                if (g_found_running) late_note("Close Game may crash (save first)");
                else notify("the Close game fix came %lld s after GTA started: Close Game may end in CE-108255-1, save first", (long long)(xage / 1000));
            }
            continue;
        }
        if (g->l == gV) {                 /* FOV and Ultrawide share the projection hook: Ultrawide wins */
            int uw = 0;
            for (int j = 0; j < n; j++) if (g_on[j] && (GROUPS[j].l == gW21 || GROUPS[j].l == gW32)) uw = 1;
            if (uw) { lg("%s: off (an Ultrawide patch is on; they can't be used together)", g->name); continue; }
        }
        if (g->l == gHZ && g_hz_off) { lg("%s: not this launch (%s)", g->name, g_hz_off); if (g_hz_off == HZ_LATE) late_note("no 120 Hz"); continue; }
        if (!g->n) { lg("%s: later, done by the payload once the game has started (data, no code bytes)", g->name); later++; continue; }
        if (in_own(g)) { lg("%s: later, once the game has started (own memory block)", g->name); later++; continue; }
        if (g->l == g_names && base != 0x400000) { lg("%s: SKIPPED (eboot base is not 0x400000)", g->name); skipped++; continue; }
        if (st[i] == S_ORIG) st[i] = group_state(base, g);   /* re-check: an earlier patch may share these bytes */
        if (st[i] == S_DONE) { lg("%s: already in place", g->name); already++; continue; }
        if (g->l == g40 && st[i] == S_ORIG) {   /* only once 120 Hz is on (fps40_in) */
            if (!g_hz_off) { lg("%s: later, once 120 Hz is on (at 60 Hz it would run at 20 FPS)", g->name); g_40_wait = 1; later++; continue; }
            fps40_left_out(g_hz_off);
            if (g_hz_off == HZ_LATE) late_note("no 40 FPS");
            else notify("40 FPS left out: it needs 120 Hz (%s). The game runs at 30.", g_hz_off);
            continue;
        }
        if (g->l == g_names) {
            uint32_t at = 0; uint8_t b = 0;
            int ta = tab_area(base, &at, &b);
            if (ta == 1) {
                lg("%s: SKIPPED: another mod's data is where the LEONIDA tab's tables go (zero tail rva %x-%x, first"
                   " foreign byte at rva %x: %02x; LPZ-Framegen, for one, writes there). Left as it is: no LEONIDA tab and"
                   " no hidden settings rows this launch, every other patch works.", g->name, TAB_LO, TAB_HI, at, b);
                if (!g_tab_noted) { g_tab_noted = 1; notify("LEONIDA tab left out: another mod uses its memory (see payload.log)"); }
                skipped++; continue;
            }
            if (ta == 2) {
                lg("%s: SKIPPED: an older VI-Patch or Leonida Enhanced tab is already in this game's memory (its row records"
                   " are in place, first different byte at rva %x: %02x). Left as it is: restart GTA VI to get this"
                   " version's tab; every other patch works.", g->name, at, b);
                if (!g_tab_noted) { g_tab_noted = 1; notify("LEONIDA tab left out: an older VI-Patch or Leonida tab is in this game. Restart GTA VI to get this one."); }
                skipped++; continue;
            }
            if (ta < 0) { lg("%s: SKIPPED (the LEONIDA tab's memory is not readable)", g->name); skipped++; continue; }
        }
        if (st[i] != S_ORIG) {
            if (st[i] == S_MIXED && group_state(base, g) == S_MIXED && g_odd_rva)
                lg("%s: SKIPPED (bytes are not 01.002.001 originals, state 2: rva %x is neither original nor ours)", g->name, g_odd_rva);
            else lg("%s: SKIPPED (bytes are not 01.002.001 originals, state %d)", g->name, st[i]);
            skipped++; continue;
        }
        if (apply_group(base, g)) { skipped++; continue; }
        lg("%s: applied", g->name); ok++;
        if (g->l == gNB) {                     /* No Bloom alone needs No lens flare's force line (shared) */
            struct pgroup f = { "", 0, 1, &gL[2] };
            if (group_state(base, &f) == S_ORIG && !apply_group(base, &f)) lg("No Bloom: force line added");
        }
        if (!strcmp(g->name, "60 FPS")) {   /* game already running: refresh the frame time it computed at 30 */
            uint32_t us = 1000000 / FPS;
            phys_rw(base + 0xe3be220, &us, 4, 1);
        }
    }
    if (skipped) notify("%d patches in place, %d skipped (see /data/leonida-ee/payload.log)", ok + already, skipped);
    else if (!ok && already) notify("%d patches already in place (an earlier run patched this game)", already);
    else notify("%d patches applied", ok + already);
    lg("done: %d applied, %d already, %d skipped, %d later", ok, already, skipped, later);
    if (g_late_note[0]) notify("started after GTA, so %s. See payload.log.", g_late_note);   /* the PS5 toast is short */
    return base;
}

/* ------------------------------------------------------------ first start after VI-Patch
   Leonida Enhanced keeps its files in DIR_. While DIR_/migrated.txt does not exist and a VI-Patch folder with
   vipatch.txt does, its settings files are copied over and the radio folder (music, can be GBs) is moved with one
   rename on the same filesystem. A file that already exists in DIR_ is never overwritten. Each copy goes to a .tmp
   name first and is renamed when complete. migrated.txt is written only when nothing failed, so a failed step is
   tried again at the next start (the failed names wait in migrate-retry.txt; only those may replace a file in DIR_,
   which then holds the defaults written after the failure). migrate-retry.txt also lists, as "kept <name>", the files
   that run kept because DIR_ already had them, and "radio moved" when it moved the music, so a retry run can tell those
   from what it copied or moved. The old folder is never deleted: it gets a note that says what was taken over and what
   is still only there. */
#define OLD_DIR   "/data/vi-patch"
#define MIG_DONE  DIR_ "/migrated.txt"
#define MIG_RETRY DIR_ "/migrate-retry.txt"
static int copy_file(const char *from, const char *to) {
    char tmp[160]; FILE *a, *b; char buf[4096]; size_t n; int r = 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", to);
    if (!(a = fopen(from, "rb"))) return -1;
    if (!(b = fopen(tmp, "wb"))) { fclose(a); return -1; }
    while ((n = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, n, b) != n) { r = -1; break; }
    if (ferror(a)) r = -1;
    fclose(a);
    if (fclose(b)) r = -1;
    if (!r && rename(tmp, to)) r = -1;
    if (r) unlink(tmp);
    return r;
}
/* vipatch.txt -> settings.txt: our comment lines in place of VI-Patch's leading ones, "Close game fix=0" (VI-Patch's
   default, written into every 1.9.x file) turned on, and the dropped features that were on collected for the player */
static int copy_settings(const char *from, const char *to, char *dropped, size_t dsz) {
    char tmp[160], b[512]; FILE *a, *o; int r = 0, head = 1; size_t dn = 0;
    snprintf(tmp, sizeof tmp, "%s.tmp", to);
    dropped[0] = 0;
    if (!(a = fopen(from, "rb"))) return -1;
    if (!(o = fopen(tmp, "wb"))) { fclose(a); return -1; }
    if (fputs(CFG_HEAD, o) < 0) r = -1;
    while (!r && fgets(b, sizeof b, a)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        if (head && (*k == '#' || *k == '\n' || *k == '\r' || !*k)) continue;   /* VI-Patch's header */
        head = 0;
        char *eq = strchr(k, '='), key[128];
        if (*k != '#' && eq && (size_t)(eq - k) < sizeof key) {
            size_t kl = (size_t)(eq - k); memcpy(key, k, kl); key[kl] = 0;
            while (kl && (key[kl - 1] == ' ' || key[kl - 1] == '\t')) key[--kl] = 0;
            if (!strcasecmp(key, "Close game fix") && atoi(eq + 1) == 0) {
                strcpy(b, "Close game fix=1\n");
                lg("  settings.txt: Close game fix turned on (VI-Patch wrote 0 as its default; it is on by default here)");
            } else if (dropped_key(key) && atoi(eq + 1) != 0) {
                dn += (size_t)snprintf(dropped + dn, dn < dsz ? dsz - dn : 0, "%s%s", dn ? ", " : "", key);
                if (dn >= dsz) dn = dsz - 1;
                lg("  settings.txt: '%s' was on; Leonida Enhanced does not have it", key);
            }
        }
        if (fputs(b, o) < 0) r = -1;
    }
    if (ferror(a)) r = -1;
    fclose(a);
    if (fclose(o)) r = -1;
    if (!r && rename(tmp, to)) r = -1;
    if (r) unlink(tmp);
    return r;
}
static int dir_empty(const char *p) {
    DIR *d = opendir(p); struct dirent *e; int empty = 1;
    if (!d) return 1;
    while (empty && (e = readdir(d))) if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) empty = 0;
    closedir(d);
    return empty;
}
static int in_list(const char *list, const char *name) {   /* list: names, one per line */
    size_t nl = strlen(name);
    for (const char *p = list; (p = strstr(p, name)); p += nl)
        if ((p == list || p[-1] == '\n') && (p[nl] == '\n' || !p[nl])) return 1;
    return 0;
}
static void list_add(char *s, size_t sz, const char *name) {
    size_t o = strlen(s);
    snprintf(s + o, o < sz ? sz - o : 0, "%s%s", o ? ", " : "", name);
}
static void migrate_from_vipatch(void) {
    static const char *FILES[] = { "vipatch.txt", "fov.txt", "freecam.txt", "gyro.txt", "gyrorows.txt", "fpfovrow.txt",
                                   "radiovol.txt", "colorfilter.txt", "store.txt", "fovrow.txt", "wxrow.init", "tdrow.init" };
    static const char OLD_STORE[] = "The Store needs a PSN connection and is not available offline.\n"
                                    "You can change this text in " OLD_DIR "/store.txt.\n";
    enum { RADIO_NONE, RADIO_MOVED, RADIO_LEFT, RADIO_FAILED };
    struct stat st; char from[128], to[128], retry[1024] = "", failed[512] = "", copied[512] = "", kept[512] = "";
    char earlier[512] = "", dropped[256] = "", failed_nl[512] = "", kept_nl[512] = "", kname[48];
    int fail = 0, radio = RADIO_NONE, again = 0, radio_earlier = 0; FILE *f;
    if (!stat(MIG_DONE, &st) || stat(OLD_DIR "/vipatch.txt", &st)) return;   /* done before, or nothing to take over */
    if ((f = fopen(MIG_RETRY, "r"))) { size_t n = fread(retry, 1, sizeof retry - 1, f); retry[n] = 0; fclose(f); again = 1; }
    lg(again ? "taking over the settings of VI-Patch from " OLD_DIR ": trying the failed steps again"
                : "first start: taking over the settings of VI-Patch from " OLD_DIR);
    for (size_t i = 0; i < sizeof FILES / sizeof FILES[0]; i++) {
        const char *name = i ? FILES[i] : "settings.txt";                     /* vipatch.txt becomes settings.txt */
        snprintf(from, sizeof from, OLD_DIR "/%s", FILES[i]); snprintf(to, sizeof to, DIR_ "/%s", name);
        if (stat(from, &st)) continue;
        if (!stat(to, &st) && !in_list(retry, FILES[i])) {
            snprintf(kname, sizeof kname, "kept %s", FILES[i]);
            if (again && !in_list(retry, kname)) {             /* the earlier run copied it */
                lg("  %s: copied at an earlier start", FILES[i]);
                list_add(earlier, sizeof earlier, i ? FILES[i] : "vipatch.txt (as settings.txt)"); continue;
            }
            lg("  %s: kept, %s is already there", FILES[i], to);
            list_add(kept, sizeof kept, i ? FILES[i] : "vipatch.txt (as settings.txt)");
            size_t o = strlen(kept_nl); snprintf(kept_nl + o, sizeof kept_nl - o, "%s\n", kname);
            continue;
        }
        if (i ? copy_file(from, to) : copy_settings(from, to, dropped, sizeof dropped)) {
            lg("  %s: copy FAILED (tried again at the next start)", FILES[i]); fail++;
            list_add(failed, sizeof failed, FILES[i]);
            size_t o = strlen(failed_nl); snprintf(failed_nl + o, sizeof failed_nl - o, "%s\n", FILES[i]);
            continue;
        }
        lg("  %s: copied to %s", FILES[i], to);
        list_add(copied, sizeof copied, i ? FILES[i] : "vipatch.txt (as settings.txt)");
    }
    /* store.txt still holding VI-Patch's default text would tell the player to edit the old folder */
    f = fopen(ST_FILE, "rb"); char cur[sizeof OLD_STORE + 1]; size_t len = 0;
    if (f) { len = fread(cur, 1, sizeof cur, f); fclose(f); }
    if (len == sizeof OLD_STORE - 1 && !memcmp(cur, OLD_STORE, len) && (f = fopen(ST_FILE, "wb"))) {
        fputs(ST_DEFAULT, f); fclose(f); lg("  store.txt: VI-Patch's default text, replaced with ours (new path)");
    }
    if (!stat(OLD_DIR "/radio", &st) && S_ISDIR(st.st_mode)) {
        if (!stat(RADIO_DIR, &st) && dir_empty(RADIO_DIR)) rmdir(RADIO_DIR);
        if (!stat(RADIO_DIR, &st)) {
            radio = RADIO_LEFT; lg("  radio/: " RADIO_DIR " already has files, so the music stays in " OLD_DIR "/radio");
        } else if (rename(OLD_DIR "/radio", RADIO_DIR)) {
            radio = RADIO_FAILED; fail++; lg("  radio/: move FAILED, the music stays in " OLD_DIR "/radio (tried again at the next start)");
        } else { radio = RADIO_MOVED; lg("  radio/: moved to " RADIO_DIR); }
    } else if (again && in_list(retry, "radio moved")) { radio_earlier = 1; lg("  radio/: moved at an earlier start"); }
    if (fail) {
        int wr = -1;
        if ((f = fopen(MIG_RETRY, "w"))) { wr = fputs(failed_nl, f) < 0 || fputs(kept_nl, f) < 0 ||
                                               ((radio == RADIO_MOVED || radio_earlier) && fputs("radio moved\n", f) < 0) ? -1 : 0; if (fclose(f)) wr = -1; }
        if (wr) lg("  " MIG_RETRY ": write FAILED: the next start keeps the files written since and does not copy them "
                   "again; copy the failed ones above from " OLD_DIR " by hand");
    } else {
        unlink(MIG_RETRY);
        if ((f = fopen(MIG_DONE, "w"))) {
            fprintf(f, "Settings taken over from %s by Leonida Enhanced Edition %s.\nCopied: %s\n", OLD_DIR, VERSION,
                    copied[0] ? copied : "nothing");
            if (earlier[0]) fprintf(f, "Copied at an earlier start: %s\n", earlier);
            if (kept[0]) fprintf(f, "Kept (already here, not overwritten): %s\n", kept);
            fprintf(f, "Radio folder: %s\n", radio == RADIO_MOVED ? "moved here" : radio_earlier ? "moved here at an earlier start" : radio == RADIO_LEFT ?
                    "not moved (" RADIO_DIR " already had files): the music is still in " OLD_DIR "/radio" : "none in " OLD_DIR);
            fprintf(f, "This file stops the takeover from running again. Delete it to take over again (files already here are kept).\n");
            fclose(f);
        }
    }
    /* the note in the old folder says what happened; it only says the folder can go when nothing is left only there */
    if ((f = fopen(OLD_DIR "/MOVED-TO-LEONIDA-EE.txt", "w"))) {
        fprintf(f, "Leonida Enhanced Edition %s took over the settings in this folder into %s.\n", VERSION, DIR_);
        if (!fail && radio != RADIO_LEFT && kept[0]) {
            fprintf(f, "%s"
                       "These files were not copied because Leonida Enhanced already had its own: %s. Their VI-Patch versions "
                       "are only here and are no longer read. Delete this folder once you do not need them.\n",
                    radio == RADIO_MOVED || radio_earlier ? "The radio folder (your music) was moved there.\n" : "", kept);
        } else if (!fail && radio != RADIO_LEFT) {
            fprintf(f, "%s"
                       "The files here are no longer read and nothing here is needed any more: you can delete this folder.\n",
                    radio == RADIO_MOVED || radio_earlier ? "The radio folder (your music) was moved there.\n" : "");
        } else {
            fprintf(f, "Not everything went over:\n");
            if (failed[0]) fprintf(f, "- These files could not be copied and are only here: %s. Leonida Enhanced tries "
                                      "again at its next start.\n", failed);
            if (radio == RADIO_FAILED) fprintf(f, "- Moving the radio folder failed: your music is still only in "
                                                  OLD_DIR "/radio. Leonida Enhanced tries again at its next start.\n");
            if (radio == RADIO_LEFT) fprintf(f, "- Your music is still in " OLD_DIR "/radio: " RADIO_DIR " already had "
                                                "files, so it was not moved. Move your music there yourself.\n");
            if (kept[0]) fprintf(f, "- These files were not copied because Leonida Enhanced already had its own: %s. Their "
                                    "VI-Patch versions are only here and are no longer read.\n", kept);
            fprintf(f, "Do not delete this folder until everything listed above is in %s%s.\n", DIR_,
                    kept[0] ? " or, for the files Leonida Enhanced already had, until you do not need their VI-Patch versions" : "");
        }
        fclose(f);
    }
    if (fail) notify("settings taken over from VI-Patch, but %d step%s failed (see payload.log). Tried again at the next "
                     "start; keep " OLD_DIR " until then.", fail, fail == 1 ? "" : "s");
    else if (radio == RADIO_LEFT) notify("settings taken over from VI-Patch. Your music stays in " OLD_DIR "/radio because "
                                         RADIO_DIR " already had files: move it there yourself.");
    else notify("settings taken over from VI-Patch");
    if (dropped[0]) notify("not in Leonida Enhanced, so now off: %s", dropped);
}

int main(void) {
    klog_printf("[leonida-ee] v%s: main() reached\n", VERSION);   /* a silent start is otherwise invisible */
    struct sockaddr_in sa; int lock = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&sa, 0, sizeof sa); sa.sin_family = AF_INET; sa.sin_port = htons(LOCK_PORT);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (lock < 0 || bind(lock, (struct sockaddr *)&sa, sizeof sa)) {
        /* the copy that runs keeps going (also an older version: then there are no web settings on port 1986 until the
           console is restarted and only this version is sent) */
        klog_printf("[leonida-ee] v%s: lock port %d busy (errno %d), another copy runs: stopping\n", VERSION, LOCK_PORT, errno);
        notify("another copy of Leonida Enhanced or VI-Patch is already running, so this one (v%s) stops. Take VI-Patch out of "
               "the autoload list. Updated? Restart the console, then send only this version.", VERSION);
        return 1;
    }
    syscall(SYS_thr_set_name, -1, "leonida-ee.elf");
    mkdir(DIR_, 0777);
    rename(DIR_ "/payload.log", DIR_ "/payload.log.1");   /* keep the previous session (one generation) */
    g_log = fopen(DIR_ "/payload.log", "w");
    {
        /* the offset of the times lg() writes, worked out by hand from local_tm (no %Z / %z: the libc may not fill
           tm_zone or tm_gmtoff) */
        time_t t = time(NULL); struct tm tm; char z[48] = "unknown (no local time)";
        if (local_tm(t, &tm)) {
            int y = tm.tm_year + 1900 - (tm.tm_mon < 2); unsigned m = (unsigned)tm.tm_mon + 1;
            long long era = (y >= 0 ? y : y - 399) / 400; unsigned yoe = (unsigned)(y - era * 400);
            unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + (unsigned)tm.tm_mday - 1;
            long long days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;   /* days since 1970 */
            long long off = days * 86400 + tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec - (long long)t;
            long long am = (off < 0 ? -off : off) + 30;
            snprintf(z, sizeof z, "UTC%c%02lld:%02lld", off < 0 ? '-' : '+', am / 3600, am / 60 % 60);
        }
        lg("Leonida Enhanced Edition v%s fw %08x, log times are %s", VERSION, kernel_get_fw_version(), z);
    }
    migrate_from_vipatch();                  /* first start after VI-Patch: its settings and music come along */

    int ng = sizeof GROUPS / sizeof GROUPS[0];
    const struct pgroup *fovg = NULL;
    for (int i = 0; i < ng; i++) if (!strcmp(GROUPS[i].name, "FOV")) fovg = &GROUPS[i];
    load_config(ng);
    for (int i = 0; i < ng; i++) lg("%s=%d", GROUPS[i].name, g_on[i]);
    webui_start();                           /* settings page on port 1986; a bind failure is only logged */
    lg("main: webui_start returned");
    int ft, fp; fov_read(&ft, &fp);          /* writes a default fov.txt if there is none */
    lg("fov.txt: %d%% / %d%%", ft, fp);
    player_start();                          /* radio player (own process), when music exists */
    player_cmd("pause");                     /* an already running player may still be playing */

    /* stays running until the console is turned off or rest mode ends the process: every GTA VI launch is
       patched again, and fov.txt is followed while the game runs */
    pid_t pid = find_gta();
    if (pid < 0) notify("ready. Start GTA VI now.");
    else gta_dated(1);
    for (;;) {
        if (pid < 0) {
            pid = wait_game();
            gta_dated(0);
            load_config(ng);                 /* the game just started: read settings.txt again (edited while we waited) */
            for (int i = 0; i < ng; i++) lg("now %s=%d", GROUPS[i].name, g_on[i]);
            player_restart();                /* rescan: music added / USB plugged in while we waited */
        }
        g_late = g_found_running && gta_age_ms() >= GTA_STARTED_MS;
        g_hz_off = hz_wanted() ? NULL : "120 Hz is off in settings.txt"; g_late_note[0] = 0; g_40_wait = 0;
        if (hz_wanted() && !kill(pid, SIGSTOP)) {   /* early, before the game opens the screen / sets up memory */
            g_pid = pid; g_cr3 = 0;
            if (hz_wanted()) hz_install(pid);          /* 120 Hz: hook sceVideoOutOpen */
            kill(pid, SIGCONT);
        }
        uint64_t base = patch_game(pid, ng);
        g_game_running = 1;
        game_loop(pid, base, base ? fovg : NULL);
        g_game_running = 0;
        pid = -1;
    }
}
