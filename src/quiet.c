/* Leonida Enhanced Edition: the looks at the console's processes for player.c and update_check.c (see quiet.h). */
#include <string.h>
#include <sys/time.h>
#include "proc_list.h"
#include "quiet.h"

/* A process called eboot.bin is a game or an app. The console's own (NPXS...) do not count, nor one without a title ID: that of a game
   can be read. YouTube is what the jailbreak starts from and can stay open: it counts only until it is this old. All other apps count,
   because they look like a game from here. */
#define HOST_TITLE "PPSA01650"
#define HOST_MS    30000

struct ages { struct look *l; struct timeval now; int host; };   /* host: YouTube has just started */
static int look_at(const struct kinfo_proc *ki, void *arg) {
    struct ages *a = arg; char title[16];
    int64_t age = (int64_t)(a->now.tv_sec - ki->ki_start.tv_sec) * 1000 + (a->now.tv_usec - ki->ki_start.tv_usec) / 1000;
    int known = ki->ki_start.tv_sec && age >= 0;           /* no start time, or the clock was set since */
    if (known && age < a->l->youngest) a->l->youngest = age;
    if (strncmp(ki->ki_comm, "eboot.bin", 9) || title_of(ki->ki_pid, title) || !strncmp(title, "NPXS", 4)) return 0;
    if (strcmp(title, HOST_TITLE)) memcpy(a->l->app, title, 10);
    else if (known && age < HOST_MS) a->host = 1;
    return 0;
}
int console_look(struct look *l) {
    struct ages a = { .l = l };
    l->app[0] = 0; l->youngest = INT64_MAX;
    gettimeofday(&a.now, NULL);
    int blind = proc_each(look_at, &a) < 0;
    return l->app[0] ? APP_OPEN : blind || a.host || l->youngest < QUIET_MS ? BUSY : QUIET;
}

static int is_named(const struct kinfo_proc *ki, void *name) { return !strcmp(ki->ki_comm, name); }
int console_runs(const char *name) { return proc_each(is_named, (void *)(uintptr_t)name) == 1; }
