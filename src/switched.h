/* On / Off Messages row: the messages that only confirm what the player has just switched and sees at once (Freecam on, a row
   changed in the tab). Off keeps them in the log. A problem, an update, "ready" and what waits for the next game start
   always show. Included by vipatch.c. */
#ifndef LEONIDA_SWITCHED_H
#define LEONIDA_SWITCHED_H
#define SWITCHED "On / off messages"   /* in settings.txt */
/* Restore All changes many rows at once. What the rows say is held while they are gone through (fov_tick): up to SAID_MAX messages then come as
   ever, more become one. The log has a line for every change anyway. A problem uses notify() and is not held. */
#define SAID_MAX 3
static char g_said[SAID_MAX][512];
static int g_said_hold, g_said_n, g_said_next;   /* rows are gone through; messages held, and how many of them are about the next game start */
static void said(const char *b, int next) {
    if (!g_said_hold) { notify("%s", b); return; }
    if (g_said_n < SAID_MAX) snprintf(g_said[g_said_n], sizeof g_said[0], "%s", b);
    g_said_n++; g_said_next += next;
}
static void said_hold(void) { g_said_hold = 1; g_said_n = g_said_next = 0; }
static void said_send(void) {
    g_said_hold = 0;
    if (g_said_n <= SAID_MAX) for (int i = 0; i < g_said_n; i++) notify("%s", g_said[i]);
    else if (g_said_next) notify("%d settings changed. From the next game start: %d of them.", g_said_n, g_said_next);
    else notify("%d settings changed", g_said_n);
}
__attribute__((format(printf, 1, 2))) static void switched(const char *fmt, ...) {
    char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    int i = cfg_index(SWITCHED);
    if (i < 0 || g_cfg[i]) said(b, 0); else lg("no message: %s", b);
}
/* a row that counts from the next game start: always shown */
__attribute__((format(printf, 1, 2))) static void switched_later(const char *fmt, ...) {
    char b[512]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    said(b, 1);
}
static int sw_get(void) {
    int i = cfg_index(SWITCHED);
    if (i < 0) return -1;
    check_value(SWITCHED, CHECK_OK, g_cfg[i] ? "shown" : "only in this log");
    return g_cfg[i];
}
static int sw_set(int v) { (void)v; return 0; }   /* orow_tick keeps it in g_cfg and settings.txt */
#endif
