/* The console's processes, one after the other: main.c, player.c and the radio player look through them the same way. */
#ifndef LEONIDA_PROC_LIST_H
#define LEONIDA_PROC_LIST_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/sysctl.h>
#include <sys/types.h>
#include <sys/user.h>

/* Two names are in there: ki_comm is the one a payload gives itself (SYS_thr_set_name) and "eboot.bin" for games and apps. What the
   console puts into ki_tdname is not known.
   Calls each(process, arg) until it answers something else than 0 and gives that back; 0 = no process did. -1 = no list. */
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
int sceKernelGetAppInfo(pid_t pid, void *info);
/* The title ID of a game or an app; -1 = it has none, or it cannot be read. */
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
#endif
