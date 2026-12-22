/* What payload.log says about the running game, so that a player's log alone shows whether each option works: the CHECK
   lines. The parts report with one call per place, nothing here changes what they do. Included by vipatch.c. */
#ifndef LEONIDA_LOG_CHECK_H
#define LEONIDA_LOG_CHECK_H
#include "data_log.h"
#ifndef HAS_DATA_LOOK
#define HAS_DATA_LOOK 0   /* data_code.h: 1 = we cannot run this version ourselves, so look before writing */
#endif
#define CALL static __attribute__((unused))   /* not every version has every part that calls it */

/* An option that is data, or that has a number to show: what its part last read back. Names are those of settings.txt or of
   the row. */
struct check_note { const char *name; int ok; char text[96]; uint32_t ran, ran_then; int counts; };
static struct check_note g_notes[24];
static int g_only_tab;                                 /* a safe start: only the LEONIDA tab and the Close game fix go in (safe_start.h) */
static long g_play_s;                                  /* seconds with a player in this game (look.h) */
static int64_t g_check_at;                             /* when the next CHECK lines are due, 0 = not in the game yet */

static struct check_note *check_note(const char *name) {
    for (size_t i = 0; i < sizeof g_notes / sizeof g_notes[0]; i++) {
        if (!g_notes[i].name) g_notes[i].name = name;
        if (!strcmp(g_notes[i].name, name)) return &g_notes[i];
    }
    return NULL;
}
#define CHECK_FIRST_MS 60000   /* the first CHECK: by then every part has set itself up */
/* A row changed something ("No Bloom", "on"): the CHECK lines come 2 s later (never before the first CHECK is due), and the last
   line of this game names it. */
static char g_row_last[96];
static int64_t g_row_at;
CALL void check_row(const char *name, const char *to) {
    snprintf(g_row_last, sizeof g_row_last, "%s: %s", name, to);
    g_row_at = now_ms();
    if (g_play_s > CHECK_FIRST_MS / 1000 && g_check_at > g_row_at + 2000) g_check_at = g_row_at + 2000;
}
/* The value an option wrote and read back (ok = it is what the option wants). Call it at every look, it only remembers. */
CALL void check_value(const char *name, int ok, const char *fmt, ...) {
    struct check_note *c = check_note(name);
    if (!c) return;
    va_list ap; va_start(ap, fmt); vsnprintf(c->text, sizeof c->text, fmt, ap); va_end(ap);
    c->ok = ok;
}
/* How often an option's code ran in this game, from a counter that code keeps. Call it at every look. */
CALL void check_ran(const char *name, uint32_t count) {
    struct check_note *c = check_note(name);
    if (c) { c->ran = count; c->counts = 1; }
}
/* A text of the player's own (song, artist, folder) for the log: its length and hash, never the text. */
CALL const char *text_id(const char *s) {
    static char b[32];
    snprintf(b, sizeof b, "%u bytes, %08x", (unsigned)strlen(s), joaat_l(s));
    return b;
}
#endif
