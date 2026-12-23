/* The console's processes, one after the other: main.c, player.c and the radio player look through them the same way. */
#ifndef LEONIDA_PROC_LIST_H
#define LEONIDA_PROC_LIST_H
#include <stdint.h>
#include <stdlib.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>

/* Calls each(process, arg) until it answers something else than 0 and gives that back; 0 = no process did. -1 = no list. */
static int proc_each(int (*each)(const struct kinfo_proc *, void *), void *arg) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}, r = 0;
    size_t sz = 0; uint8_t *buf;
    if (sysctl(mib, 4, NULL, &sz, NULL, 0) || !(buf = malloc(sz))) return -1;
    if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
    for (uint8_t *p = buf; !r && p < buf + sz;) {
        const struct kinfo_proc *ki = (const struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0) break;
        p += ki->ki_structsize;
        if (ki->ki_pid > 0) r = each(ki, arg);
    }
    free(buf);
    return r;
}
#endif
