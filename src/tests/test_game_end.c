/* How a game ended (game_end.h): crash dumps in a folder of its own, and the kernel's note about the end of the process. */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define VERSION "test"
enum { END_CLOSED, END_CRASHED, END_UNKNOWN };
static char logged[512], g_gta_title[16] = "PPSA38500";
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); }
static int64_t age_ms;
static int64_t gta_age_ms(void) { return age_ms; }
#define DUMPS "sce_coredumps.0"
#include "game_end.h"

static int watched, status, no_watch, waits;                   /* status -1 = the note does not come within the 5 s */
static const char *late, *early;                               /* a dump that is there only when the process has ended, or only until then */
static int open_fds(void) { int n = 0; for (int i = 3; i < 64; i++) n += fcntl(i, F_GETFD) >= 0; return n; }
int kqueue(void) { return no_watch == 2 ? -1 : open("/dev/null", O_RDONLY); }
int kevent(int kq, const struct kevent *in, int nin, struct kevent *out, int nout, const struct timespec *most) {
    assert(fcntl(kq, F_GETFD) >= 0);
    if (nin) {
        assert(nin == 1 && !nout && in->filter == EVFILT_PROC && in->flags == EV_ADD && in->fflags == NOTE_EXIT);
        watched = (int)in->ident;
        return -!!no_watch;
    }
    assert(nout == 1 && most && most->tv_sec == 5);
    waits++;
    if (late) assert(!mkdir(late, 0755));
    if (early) assert(!rmdir(early));
    out->data = 9;
    if (status < 0) return 0;
    out->data = status;
    return 1;
}
static int ends(int how) { end_watch(77); int r = game_end(); assert(!open_fds()); return r == how; }
static const char *folder(const char *title, long long at) {   /* seconds from now */
    static char b[64];
    snprintf(b, sizeof b, DUMPS "/%s_%lld", title, (long long)time(NULL) + at);
    return b;
}
static int said(const char *s) { return strstr(logged, s) != NULL; }

int main(void) {
    char tmp[] = "/tmp/game_end_XXXXXX", old[64];
    assert(mkdtemp(tmp) && !chdir(tmp));
    age_ms = 60000; status = 9;
    /* the folder cannot be read: not known, but the game's own handler still tells */
    assert(ends(END_UNKNOWN) && said("GTA VI ended, not known why (exit status 0x9, crash dumps not readable)"));
    status = 0x8b00; assert(ends(END_CRASHED) && said("GTA VI crashed (exit status 0x8b00, no crash dump)"));
    assert(!mkdir(DUMPS, 0755));
    /* closed */
    status = 9; assert(ends(END_CLOSED) && watched == 77 && waits == 3 && said("GTA VI was closed (exit status 0x9, no crash dump)"));
    status = 0; assert(ends(END_CLOSED) && said("exit status 0x0")); status = 15; assert(ends(END_CLOSED));
    status = -1; assert(ends(END_UNKNOWN) && said("GTA VI ended, not known why (exit status not known, no crash dump)"));
    /* the process could not be watched: nothing is waited for, and only a dump tells */
    waits = 0;
    for (no_watch = 1; no_watch < 3; no_watch++) assert(ends(END_UNKNOWN) && said("exit status not known"));
    assert(!waits);
    assert(!mkdir(strcpy(old, folder("PPSA38500", -3)), 0755));
    for (no_watch = 1; no_watch < 3; no_watch++) assert(ends(END_CRASHED) && said("GTA VI crashed (exit status not known, a crash dump)"));
    no_watch = 0; status = -1; assert(ends(END_CRASHED) && !rmdir(old));
    /* a fault's signal, or the game's own exit with 128 + the signal; ended itself with something else: not known */
    static const int faults[] = { 4, 5, 6, 8, SIGBUS, 11, SIGSYS };
    for (size_t i = 0; i < sizeof faults / sizeof *faults; i++) {
        status = faults[i]; assert(ends(END_CRASHED));
        status = faults[i] | 0x80; assert(ends(END_CRASHED));  /* with the core bit */
        status = (128 + faults[i]) << 8; assert(ends(END_CRASHED));
    }
    status = (128 + 9) << 8; assert(ends(END_UNKNOWN)); status = 0x100; assert(ends(END_UNKNOWN) && said("not known why (exit status 0x100, no crash dump)"));
    status = 11 << 8; assert(ends(END_UNKNOWN));
    /* the dump: this game's only, made since it started */
    status = 9;
    static const struct { const char *title; int at, how; } DUMP[] = {
        { "PPSA38500", 0, END_CRASHED }, { "PPSA38500", -59, END_CRASHED }, { "PPSA38500", -61, END_CLOSED }, { "PPSA38500", -90000, END_CLOSED },
        { "PPSA01547", -3, END_CLOSED }, { "NPXS40158", -3, END_CLOSED }, { "PPSA385001", -3, END_CLOSED }, { "PPSA38500_9", -3, END_CLOSED },
    };
    for (size_t i = 0; i < sizeof DUMP / sizeof *DUMP; i++) {
        assert(!mkdir(strcpy(old, folder(DUMP[i].title, DUMP[i].at)), 0755));
        assert(ends(DUMP[i].how) && !rmdir(old));
    }
    snprintf(old, sizeof old, DUMPS "/PPSA38500-%lld", (long long)time(NULL)); assert(!mkdir(old, 0755) && ends(END_CLOSED) && !rmdir(old));
    /* it is looked for before the wait, and once more after it */
    late = folder("PPSA38500", -1); assert(ends(END_CRASHED)); assert(!rmdir(late)); late = NULL;
    early = folder("PPSA38500", -1); assert(!mkdir(early, 0755) && ends(END_CRASHED)); early = NULL;
    /* a game that was watched but not followed to its end (another version) leaves nothing open */
    end_watch(5); end_watch(6); assert(watched == 6 && open_fds() == 1); assert(ends(END_CLOSED));
    assert(!rmdir(DUMPS) && !chdir("/") && !rmdir(tmp));
    puts("game end: ok");
    return 0;
}
