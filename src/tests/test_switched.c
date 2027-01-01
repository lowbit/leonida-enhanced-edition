/* The On / Off Messages row (switched.h): off keeps a plain on / off message in the log, on shows it. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int g_cfg[2], here = 1, shown, logged;
static char last[600];
static int cfg_index(const char *name) { assert(!strcmp(name, "On / off messages")); return here ? 1 : -1; }
static void keep(const char *f, va_list a) { vsnprintf(last, sizeof last, f, a); }
static void notify(const char *f, ...) { va_list a; va_start(a, f); keep(f, a); va_end(a); shown++; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); keep(f, a); va_end(a); logged++; }
enum { CHECK_OK = 1 };
static char value[64];
static void check_value(const char *name, int ok, const char *f, ...) { cfg_index(name); assert(ok); va_list a; va_start(a, f); vsnprintf(value, sizeof value, f, a); va_end(a); }
#include "switched.h"

int main(void) {
    g_cfg[1] = 1; switched("FOV %d%%", 80);
    assert(shown == 1 && !logged && !strcmp(last, "FOV 80%") && sw_get() == 1 && !strcmp(value, "shown"));
    g_cfg[1] = 0; switched("%s %s", "Freecam", "on");
    assert(shown == 1 && logged == 1 && !strcmp(last, "no message: Freecam on") && sw_get() == 0 && !strcmp(value, "only in this log"));
    here = 0; switched("Freecam off"); assert(shown == 2 && sw_get() == -1 && !sw_set(1));   /* the setting is not known: as before */

    /* rows gone through: up to three messages come one by one and in order, more are one; a problem is not held */
    here = 1; g_cfg[1] = 1; shown = logged = 0;
    said_hold(); switched("Prone off"); switched_later("120 Hz on from the next game start"); assert(!shown);
    notify("a problem"); assert(shown == 1);
    said_send(); assert(shown == 3 && !strcmp(last, "120 Hz on from the next game start"));
    said_hold(); for (int i = 0; i < 9; i++) switched("row %d", i);
    switched_later("Frame rate 60 FPS from the next game start"); said_send();
    assert(shown == 4 && !strcmp(last, "10 settings changed. From the next game start: 1 of them."));
    said_hold(); for (int i = 0; i < 4; i++) switched("row %d", i);
    said_send(); assert(shown == 5 && !strcmp(last, "4 settings changed"));
    g_cfg[1] = 0; said_hold(); for (int i = 0; i < 9; i++) switched("row %d", i);
    switched_later("120 Hz on from the next game start"); said_send();
    assert(shown == 6 && logged == 9 && !strcmp(last, "120 Hz on from the next game start"));   /* off: the next game start is still said */
    said_hold(); said_send(); assert(shown == 6);           /* nothing was changed */
    switched_later("Skip intro logos off from the next game start"); assert(shown == 7);   /* not held any more */
    puts("on / off messages: shown, only in the log, many at once as one");
    return 0;
}
