/* How a game ended: it crashed, or it was closed. Nothing is asked of the game for it, both signs are the console's own:
   - A crash dump. The console writes DUMPS/<title ID>_<seconds since 1970>/ before it takes a crashed game away, and deletes it 1 to 4 s
     after that. A game the player closes leaves none. This is every crash the console sees, Close Game with CE-108255-1 too.
   - The exit status, from the kernel's note about the end of the process: the game has its own handler for some faults and then ends
     itself, without a dump, with 128 + the signal (0x8b was seen).
   Not seen: a crash of which the console makes no dump, and a game that hangs until the player closes it: both look like a close.
   A console that goes off ends this payload too, so nothing is said. Included by main.c. */
#ifndef LEONIDA_GAME_END_H
#define LEONIDA_GAME_END_H
#include <dirent.h>
#include <signal.h>
#include <sys/event.h>
#ifndef DUMPS
#define DUMPS "/user/devlog/system/sce_coredumps.0"
#endif
static int g_end_kq = -1;

static void end_watch(pid_t pid) {      /* as soon as the game is there */
    struct kevent ev;
    if (g_end_kq >= 0) close(g_end_kq);
    g_end_kq = kqueue();
    EV_SET(&ev, (uintptr_t)pid, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, NULL);
    if (g_end_kq < 0 || !kevent(g_end_kq, &ev, 1, NULL, 0, NULL)) return;
    close(g_end_kq);
    g_end_kq = -1;
}
static int end_dump(void) {             /* 1 = this game left a dump, 0 = it did not, -1 = the folder cannot be read */
    int64_t start = (int64_t)time(NULL) - gta_age_ms() / 1000;               /* an older one may lie there: only one made since then counts */
    size_t n = strlen(g_gta_title);
    DIR *d = opendir(DUMPS);
    struct dirent *e;
    int found = 0;
    if (!d) return -1;
    while (!found && (e = readdir(d))) found = !strncmp(e->d_name, g_gta_title, n) && e->d_name[n] == '_' && atoll(e->d_name + n + 1) >= start;
    closedir(d);
    return found;
}
static int end_fault(int status) {      /* ended by the signal of a fault, or by the game's own handler of one */
    int s = status & 0x7f ? status & 0x7f : (status >> 8 & 0xff) - 128;
    return s == SIGILL || s == SIGTRAP || s == SIGABRT || s == SIGFPE || s == SIGBUS || s == SIGSEGV || s == SIGSYS;
}
int game_end(void) {                    /* called when the game is gone; waits for the end of its process, which takes a moment */
    static const struct timespec most = { 5, 0 };
    struct kevent ev;
    char st[32] = "exit status not known";
    int status = -1, dump = end_dump();                                      /* first of all: it does not stay long */
    if (g_end_kq >= 0) {
        if (kevent(g_end_kq, NULL, 0, &ev, 1, &most) == 1) status = (int)ev.data;
        close(g_end_kq);
        g_end_kq = -1;
    }
    if (dump <= 0) dump = end_dump();
    if (status >= 0) snprintf(st, sizeof st, "exit status 0x%x", status);
    if (dump > 0 || end_fault(status)) {
        lg("GTA VI crashed (%s, %s): waiting for the next launch", st, dump > 0 ? "a crash dump" : "no crash dump");
        return END_CRASHED;
    }
    if (dump < 0 || status < 0 || (status && !(status & 0x7f))) {             /* a sign is missing, or it ended itself with an error */
        lg("GTA VI ended, not known why (%s, %s): waiting for the next launch", st, dump < 0 ? "crash dumps not readable" : "no crash dump");
        return END_UNKNOWN;
    }
    lg("GTA VI was closed (%s, no crash dump): waiting for the next launch", st);
    return END_CLOSED;
}
#endif
