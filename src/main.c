/* Leonida Enhanced Edition for Grand Theft Auto VI: the program start.
 * Based on VI-Patch 1.9.5 by ZiZc3 and its contributors (README.md).
 * What the payload does once, whatever the version of the game: the lock, the log, the takeover of VI-Patch's settings,
 * waiting for GTA VI and the check which version it is. The core of that version (vipatch.c, compiled once per folder
 * in game/) does the rest.
 * Log: /data/leonida-ee/payload.log
 */
#include <dirent.h>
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
#include <sys/syscall.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "game_build.h"
#include "leonida.h"
#include "phys_mem.h"
#include "player.h"
#include "proc_list.h"
#include "update_check.h"

#define LOCK_PORT 47991
/* The build's number: the first digits of the SHA-256 over its sources, given by the Makefile. */
#ifndef BUILD_ID
#define BUILD_ID "without a build number"
#endif
const char g_build[] = "Leonida Enhanced Edition v" VERSION " (" BUILD_ID ")";
#define OLD_LOGS 5

typedef struct { char pad[45]; char msg[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);

static FILE *g_log;
static long g_log_size;
#define LOG_MAX 1000000                /* about 20 hours of play; then the next file, as after a start */
/* Broken-down local time from the libc's localtime_r (Sony's localtime_s underneath). The struct is zeroed first and
   only trusted when the day got filled in, so it does not matter whether the call returns the pointer or 0, or leaves
   tm_gmtoff / tm_zone unset. Returns 0 when nothing came back. */
static int local_tm(time_t t, struct tm *tm) {
    memset(tm, 0, sizeof *tm);
    (void)localtime_r(&t, tm);
    return tm->tm_mday >= 1 && tm->tm_mday <= 31 && tm->tm_mon >= 0 && tm->tm_mon <= 11;
}
static void log_open(void) {
    if (g_log) fclose(g_log);
    for (int i = OLD_LOGS; i > 0; i--) {                  /* payload.log -> .1 -> .2 ..., the oldest goes */
        char from[64], to[64];
        snprintf(from, sizeof from, i > 1 ? DIR_ "/payload.log.%d" : DIR_ "/payload.log", i - 1);
        snprintf(to, sizeof to, DIR_ "/payload.log.%d", i);
        rename(from, to);
    }
    g_log = fopen(DIR_ "/payload.log", "w");
    g_log_size = 0;
}
/* payload.log: one session per file (or LOG_MAX bytes), the OLD_LOGS before it kept as payload.log.1 (the last) and up. Each
   line starts with the time from local_tm, to the millisecond, in the time zone named in the first line (the payload may only
   see UTC), so crashes and notes can be lined up with other logs. */
void lg(const char *fmt, ...) {
    char b[1024]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    if (g_log) {
        struct timeval tv; struct tm tm; char ts[32] = "";
        gettimeofday(&tv, NULL);
        time_t t = tv.tv_sec;
        if (local_tm(t, &tm)) strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);
        g_log_size += fprintf(g_log, "%s.%03d %s\n", ts, (int)(tv.tv_usec / 1000), b); fflush(g_log);
        if (g_log_size > LOG_MAX) {
            log_open();
            if (g_log) g_log_size += fprintf(g_log, "%s: the log goes on here, the part before is payload.log.1\n", g_build);
        }
    }
    klog_printf("[leonida-ee] %s\n", b);
}
/* A line that is on the disk before the next step runs: when the console dies in that step, the log still names it. */
void lg_step(const char *what) {
    lg("%s", what);
    if (g_log) fsync(fileno(g_log));
}
void notify(const char *fmt, ...) {
    notify_t n; va_list ap; memset(&n, 0, sizeof n);
    strcpy(n.msg, "Leonida Enhanced: ");
    va_start(ap, fmt); vsnprintf(n.msg + strlen(n.msg), 2000, fmt, ap); va_end(ap);
    lg("NOTE %s", n.msg);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}

/* ------------------------------------------------------------ game process */
static struct timeval g_gta_start;   /* find_gta: the kernel's start time (ki_start, wall clock) of the game it found */
char g_gta_title[16];       /* find_gta: its title ID (game_titles in game_build.h; identify_game checks the code) */
static int is_gta(const struct kinfo_proc *ki, void *pid) {
    char tid[16];
    if (strncmp(ki->ki_comm, "eboot.bin", 9) || title_of(ki->ki_pid, tid) || !game_title_known(tid)) return 0;
    *(pid_t *)pid = ki->ki_pid; g_gta_start = ki->ki_start; memcpy(g_gta_title, tid, 10);
    return 1;
}
pid_t find_gta(void) {
    pid_t found = -1;
    proc_each(is_gta, &found);
    return found;
}
/* The game's age, from when its process started: now_ms() time of the start in g_gta_t0. A game this payload waited
   for was found within 20 ms of its start; one already running when the payload started is dated by the kernel
   (ki_start), so a payload loaded in the first seconds of a launch is not taken for a late one. */
static int64_t g_gta_t0;
int g_found_running;  /* the game was already running when this payload started (late load or restart) */
int64_t gta_age_ms(void) { return now_ms() - g_gta_t0; }
static void gta_dated(pid_t pid, int running) {
    static pid_t last; static struct timeval start;
    if (pid == last && start.tv_sec && start.tv_sec == g_gta_start.tv_sec && start.tv_usec == g_gta_start.tv_usec) return;   /* run_game left it for a moment: its age goes on. Without a start time it could be another game with that pid */
    last = pid; start = g_gta_start;
    g_found_running = running;
    g_gta_t0 = now_ms();
    if (!running) return;
    struct timeval now; gettimeofday(&now, NULL);
    int64_t age = g_gta_start.tv_sec ? (int64_t)(now.tv_sec - g_gta_start.tv_sec) * 1000 + (now.tv_usec - g_gta_start.tv_usec) / 1000 : -1;
    if (age < 0) { g_gta_t0 -= 3600000; lg("GTA VI was already running (start time not readable: taken as long running)"); return; }
    g_gta_t0 -= age;
    lg("GTA VI was already running, for %lld ms", (long long)age);
}

#include "game_end.h"

static int game_read(uint64_t va, void *buf, size_t len) {
    return phys_rw(va, buf, len, 0);
}

/* One core per supported version of the game, the newest first (game/<version>/build.h names them). */
extern const struct game_core core_01003001, core_01002001;
static const struct game_core *const CORES[] = { &core_01003001, &core_01002001 };
#define NCORES (sizeof CORES / sizeof CORES[0])

/* Called for every launch, including a payload restart: the core for this game, NULL = leave it alone. Wait for
   readable text without stopping the game. A mismatch is final for this launch, and nothing is written to that game:
   the player is told once, with the versions this build is for. */
static const struct game_core *identify_game(pid_t pid, uint64_t *base) {
    const struct game_core *core = NULL;
    enum game_build result = GAME_UNREADABLE;
    for (int i = 0; i < 4000; i++) {
        *base = eboot_base(pid);
        if (*base && (g_cr3 = proc_cr3(pid))) {
            result = game_pick(CORES, NCORES, *base, game_read, &core);
            if (result != GAME_UNREADABLE) break;
        }
        if (i % 20 == 0 && find_gta() != pid) return NULL;
        usleep(5000);
    }
    if (result == GAME_MATCH && core->settings()) {
        lg("GTA VI %s %s pid %d base 0x%llx (title ID accepted: its code matches)", g_gta_title, core->version, pid,
           (unsigned long long)*base);
        return core;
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
        notify("could not read the code of this GTA VI, so nothing was changed (see payload.log).");
    else
        notify("this GTA VI (%s) is a version Leonida " VERSION " does not know, or another mod changed its code: nothing was "
               "changed. It is for GTA VI %s.", g_gta_title, known);
    return NULL;
}

/* features VI-Patch had and Leonida Enhanced dropped: their lines stay in settings.txt and are ignored */
static const char *const DROPPED[] = { "Mandy replaces Lucia", "Vicky replaces Lucia", "Weather fix Classic" };
int dropped_key(const char *k) {
    for (size_t i = 0; i < sizeof DROPPED / sizeof DROPPED[0]; i++) if (!strcasecmp(k, DROPPED[i])) return 1;
    return 0;
}

/* game not running: wait for it (checked every 20 ms, as before, so Skip intro logos is in time), and keep the radio
   player ready meanwhile. ready_told: the player of the game was told to start it; after_game: one has just closed */
static pid_t wait_game(int *ready_told, int after_game) {
    player_home_begin(!*ready_told, after_game);
    for (;;) {
        pid_t pid = find_gta();
        if (pid > 0) { update_away(); return pid; }
        int settled = player_home(update_asking());      /* one thing at a time: no player is loaded while the question is under way, */
        if (settled && !*ready_told) { if (settled == 1) notify("ready. Start GTA VI now."); *ready_told = 1; }
        update_home(!settled);                           /* and no question while the player is being started */
        usleep(20000);
    }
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
   default, written into every 1.9.x file) left out so that ours counts, and the dropped features that were on collected
   for the player */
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
                lg("  settings.txt: Close game fix=0 left out (VI-Patch wrote it as its default; ours depends on the version of GTA VI)");
                continue;
            }
            if (dropped_key(key) && atoi(eq + 1) != 0) {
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
        fputs(ST_DEFAULT_TEXT, f); fclose(f); lg("  store.txt: VI-Patch's default text, replaced with ours (new path)");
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
    struct sockaddr_in sa; int lock = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&sa, 0, sizeof sa); sa.sin_family = AF_INET; sa.sin_port = htons(LOCK_PORT);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (lock < 0 || bind(lock, (struct sockaddr *)&sa, sizeof sa)) {
        notify("another copy of Leonida Enhanced or VI-Patch is already running, so this one stops. Take VI-Patch out of the "
               "autoload list.");
        return 1;
    }
    syscall(SYS_thr_set_name, -1, "leonida-ee.elf");
    mkdir(DIR_, 0777);
    log_open();
    /* the test builds 2.2.0-test1 to 3.0.0-rc2b left 4.7 MB of 01.002.001's scripts here, which nothing reads any more */
    unlink(DIR_ "/ui-module-01.002.001.bin"); unlink(DIR_ "/ui-module-01.002.001.bin.tmp");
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
        lg("%s fw %08x, log times are %s", g_build, kernel_get_fw_version(), z);
    }
    int first_match = 1;
    /* stays running until the console is turned off or the process is ended: every GTA VI launch is
       patched again, and fov.txt is followed while the game runs */
    pid_t pid = find_gta();
    int ready_told = pid > 0, after_game = 0;
    if (pid > 0) gta_dated(pid, 1);
    for (;;) {
        if (pid < 0) {
            pid = wait_game(&ready_told, after_game);
            gta_dated(pid, 0);
        }
        after_game = 1;
        end_watch(pid);
        uint64_t base;
        const struct game_core *core = identify_game(pid, &base);
        if (!core) {
            while (find_gta() == pid) usleep(100000);
            pid = -1;
            continue;
        }
        if (first_match) {
            migrate_from_vipatch();
            first_match = 0;
        }
        core->run(pid, base, g_cr3);
        pid = -1;
    }
}
