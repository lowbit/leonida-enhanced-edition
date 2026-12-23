/* What the console is doing: is it quiet, is a game or an app open, has something just started? The radio player's start (player.c) and the
   question for a newer version (update_check.c) wait for the same moment. */
#ifndef LEONIDA_QUIET_H
#define LEONIDA_QUIET_H
#include <stdint.h>

#define QUIET_MS  5000                       /* no process on the console is younger */
#define CLOSED_MS 20000                      /* so long after GTA VI or another game or app was last there */

#pragma GCC visibility push(hidden)
enum { QUIET, BUSY, APP_OPEN };              /* BUSY: something has just started, or there is no list of processes */
struct look { char app[16]; int64_t youngest; };   /* APP_OPEN: its title ID. The youngest process in ms, INT64_MAX = not known */
int console_look(struct look *l);
int console_runs(const char *name);         /* 1 = a payload that gave itself this name */
#pragma GCC visibility pop
#endif
