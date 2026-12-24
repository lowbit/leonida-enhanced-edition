/* Uncensored (uncensored.h) on a simulated start of the game: its own start code reads the region from param.json, runs the
   patched or unpatched instruction out of the image, and stores the word. */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
static uint8_t code[8];
static uint32_t word, param;
static int64_t clock_ms, runs_ms, start_ms, loads_ms, bss_ms;  /* now, how long the game has run, when its start code runs, when its code and the word are there */
static uint64_t g_base = 0x400000, g_cr3 = 1;
static int g_on[48], g_cfg[48], g_late, stopped, stops, writes, notes, gone, write_fails, baggies;
static char g_gta_title[16], logged[8192], note[512];
static const char HZ_LATE[] = "late";
static void lg(const char *f, ...) {
    size_t k = strlen(logged);
    va_list a; va_start(a, f); vsnprintf(logged + k, sizeof logged - k, f, a); va_end(a);
}
static void notify(const char *f, ...) { snprintf(note, sizeof note, "%s", f); notes++; }
static int64_t now_ms(void) { return clock_ms; }
static int64_t gta_age_ms(void) { return clock_ms; }
static uint32_t joaat_l(const char *s) { return (uint32_t)strlen(s); }
static uint64_t proc_cr3(pid_t pid) { (void)pid; return gone ? 0 : g_cr3; }
static int pictures, soons, shops, closes, g_own_gone; static pid_t g_pid;   /* closes: the game does, in the baggie's part (1), its picture's (2) or the shops' (3) */
static int own_gone(pid_t pid) { if (!proc_cr3(pid)) g_own_gone = 1; return g_own_gone; }
static void baggie_tick(void) { assert(!(word & 0x40200) && word && !gone); baggies++; gone = closes == 1; }
static void bagpic_tick(void) { assert(!(word & 0x40200) && word && !gone); pictures++; gone = closes == 2; }
static void bagpic_soon(void) { assert(!gone); soons++; }
static void sp_tick(void) { assert(!(word & 0x40200) && word && !gone); shops++; gone = closes == 3; }
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int hexb(const char *h, uint8_t *o) { int n = 0; unsigned v; for (; sscanf(h, "%2x", &v) == 1; h += 2) o[n++] = (uint8_t)v; return n; }
static const uint8_t VIP[8] = { 0x40, 0x0F, 0xB6, 0xCF, 0x80, 0xCD, 0x10, 0x90 };   /* VI-Patch's Uncensored: movzx ecx, dil; or ch, 0x10 */
static void region(void) {                                     /* the game's own code: mov ecx, edi; or / and ecx, imm32; store */
    uint32_t imm; memcpy(&imm, code + 4, 4);
    if (!memcmp(code, VIP, 8)) { word = 0x1010; return; }
    assert(code[0] == 0x89 && code[1] == 0xF9 && code[2] == 0x81 && (code[3] == 0xC9 || code[3] == 0xE1));
    word = code[3] == 0xC9 ? param | imm : param & imm;
}
static void passes(int ms) {
    while (ms--) {
        clock_ms++;
        if (stopped) continue;
        if (++runs_ms == start_ms - 1) word = param;           /* what sceAppContentAppParamGetInt leaves there for a moment */
        if (runs_ms == start_ms || runs_ms == start_ms + 20) region();
    }
}
static int phys_rw(uint64_t a, void *b, size_t n, int wr) {
    if (a == g_base + REGION_WORD) { assert(!wr && n == 4); if (runs_ms < bss_ms) return -1; memcpy(b, &word, 4); return 0; }   /* the word is never written */
    assert(a == g_base + gUC[0].rva && n == 8);
    if (wr) { assert(stopped && !gone); writes++; if (write_fails) return -1; memcpy(code, b, 8); return 0; }
    if (runs_ms < loads_ms) { memset(b, 0, 8); return 0; }
    memcpy(b, code, 8);
    return 0;
}
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int group_state(uint64_t base, const struct pgroup *g) {
    uint8_t cur[8], o[8], w[8];
    assert(g->n == 1 && hexb(g->l->orig, o) == 8 && hexb(g->l->new_, w) == 8);
    if (phys_rw(base + g->l->rva, cur, 8, 0)) return S_FAIL;
    return !memcmp(cur, o, 8) ? S_ORIG : !memcmp(cur, w, 8) ? S_DONE : S_MIXED;
}
static int apply_group(uint64_t base, const struct pgroup *g) { uint8_t w[8]; hexb(g->l->new_, w); return phys_rw(base + g->l->rva, w, 8, 1); }
static int fake_kill(pid_t pid, int sig) { (void)pid; stopped = sig == SIGSTOP; stops += stopped; return 0; }
#define kill fake_kill
#define usleep(us) passes((us) / 1000)
#include "log_check.h"
#include "uncensored.h"
#pragma GCC diagnostic pop
#undef assert
#define assert(x) ((x) ? (void)0 : (fprintf(stderr, "%d: %s\n%s\n", __LINE__, #x, logged), abort()))

/* one start: Leonida finds the game after `found` ms, `start` = when the game's own code runs */
static void start(const char *title, uint32_t from_param, int start, int found) {
    strcpy(g_gta_title, title); param = from_param; start_ms = start; hexb(gUC[0].orig, code);
    word = 0; clock_ms = runs_ms = loads_ms = bss_ms = baggies = pictures = soons = shops = stops = writes = notes = stopped = gone = write_fails = g_late = 0; logged[0] = 0;
    memset(g_notes, 0, sizeof g_notes);
    g_on[cfg_index("Uncensored")] = g_cfg[cfg_index("Uncensored")] = 1;
    passes(found);
}
static void install(void) {                                    /* as run_game */
    uc_new_game();
    if (uc_wanted()) { fake_kill(1, SIGSTOP); uc_install(1, g_base); fake_kill(1, SIGCONT); }
    if (!g_uc.in_at) uc_tell();
}
static int told(int times) {                                   /* the one message, so often */
    return notes == times && uc_lost() == !!times && (!times || (strstr(note, "a save you load now loses its items") && strstr(note, "Close GTA now and start it again")));
}
static void play(int ms) { for (; ms > 0; ms -= 50) { passes(50); uc_look(); } }
static int has(const char *s) { return strstr(logged, s) != NULL; }
static int check(int ok, const char *s) { const struct check_note *c = check_find("Uncensored", 0); return c && c->ok == ok && strstr(c->text, s); }
#define AU "PPSA38500"

int main(void) {
    const int me = cfg_index("Uncensored");
    assert(me >= 0 && !GROUPS[me].def && GROUPS[me].n == 1);
    /* in time: bits 9 and 18 gone, the rest as the game's own code leaves it */
    start(AU, 0x41210, 300, 3); install(); assert(!g_uc_off && writes == 1 && has("applied, first of all") && has("title PPSA38500, region word 0x0 (the game has not set it yet)"));
    logged[0] = 0; play(1000); assert(!strstr(logged, "TOO LATE") && word == 0x1010);
    play(500); assert(has("title PPSA38500, region word 0x1010, in time (it was 0x0 when the code went in)") && check(CHECK_OK, "0x1010, in time") && !notes);
    logged[0] = 0; play(120000); assert(!logged[0] && check(CHECK_OK, "in time") && writes == 1 && baggies > 110 && pictures == baggies && shops == baggies && soons >= 18 * (baggies - 1));   /* told once; the baggie once a second, the pictures' next step in every turn between */
    /* the game closes in one of the three parts: those after it are not run, and game_loop knows it in the same turn */
    for (closes = 1; closes < 4; closes++) {
        start(AU, 0x41210, 300, 3); install(); pictures = shops = g_own_gone = 0; for (int i = 0; i < 100 && !g_own_gone; i++) { assert(!gone); play(50); }
        assert(gone && g_own_gone && baggies == 1 && pictures == (closes > 1) && shops == (closes > 2));
    }
    closes = g_own_gone = 0;
    /* a start that takes long: told after a second that the word is not there, and again when it is */
    start(AU, 0x41210, 5000, 3); install(); logged[0] = 0; play(1100); assert(has("region word 0x0, the game has not set it yet") && check(CHECK_WAITS, "0x0"));
    play(6000); assert(has("0x1010, in time (it was 0x0 when the code went in)") && check(CHECK_OK, "in time"));
    /* between the game's two calls: still in time, the second one runs our code */
    start(AU, 0x41210, 300, 310); assert(word == 0x41210); install(); logged[0] = 0; assert(!g_uc_off); play(2000);
    assert(word == 0x1010 && has("in time (it was 0x41210 when the code went in)") && !has("TOO LATE") && !notes);
    /* too late: said in the log, in the CHECK and to the player, and the word stays as it is */
    start(AU, 0x41210, 300, 2000); install(); assert(!g_uc_off && writes == 1); play(2000);
    assert(word == 0x41210 && has("region word 0x41210, TOO LATE") && check(CHECK_WRONG, "0x41210, TOO LATE") && told(1) && has("TOO LATE, the game had run its own code before (it was 0x41210 when the code went in)"));
    play(60000); assert(told(1) && !baggies);
    /* the payload loaded after GTA: nothing written; loaded again in a patched game: found in place */
    start(AU, 0x41210, 300, 20000); g_late = 1; install(); assert(g_uc_off == HZ_LATE && !writes && told(1)); play(2000); assert(!check_find("Uncensored", 0));
    start(AU, 0x41210, 300, 3); install(); play(20000); g_late = 1; logged[0] = 0; install(); assert(!g_uc_off && writes == 1 && has("already in place") && has("0x1010"));
    logged[0] = 0; play(2000); assert(has("0x1010, in time (it was 0x1010 when Leonida looked first)") && !notes);
    /* another copy of the game: not touched, not even stopped, and why */
    static const char *const OTHER[] = { "PPSA01547", "PPSA29660" };
    for (int i = 0; i < 2; i++) {
        start(OTHER[i], 0x41210, 300, 3); install(); play(2000);
        assert(!writes && !stops && !notes && strstr(g_uc_off, "only the AU/NZ copy PPSA38500") && word == 0x41210 && !logged[0] && !check_find("Uncensored", 0));
    }
    /* the row off: nothing at all */
    start(AU, 0x41210, 300, 3); g_on[me] = g_cfg[me] = 0; assert(!uc_wanted()); install(); play(2000); assert(!writes && !stops && !notes && word == 0x41210 && !logged[0]);
    /* a safe start: off in this game, on in settings.txt */
    start(AU, 0x41210, 300, 3); g_on[me] = 0; install(); assert(!writes && !stops && told(1));
    /* switched on or off by its row in the game: the word and the code stay (a start row writes settings.txt only) */
    start(AU, 0x41210, 300, 3); install(); play(2000); g_on[me] = 0; play(2000); assert(word == 0x1010 && writes == 1);
    /* a word that does not hide the items (seen when the game had already set it) */
    start(AU, 0x1010, 300, 400); install(); assert(!writes && strstr(g_uc_off, "not hidden") && told(0)); start(AU, 0x41010, 300, 400); install(); assert(!writes && strstr(g_uc_off, "not the one of this copy") && told(1));   /* one of the two bits: nobody knows */
    /* the same found late: the game does not hide them, so nobody is asked to close it */
    start(AU, 0x1010, 300, 20000); g_late = 1; install(); play(2000); assert(!writes && !strcmp(g_uc_off, UC_SHOWN) && told(0));
    /* VI-Patch's bytes at the place: only the word can say that the items are there. Early, late, and with the word already set */
    for (int found = 3; found < 30000; found = found * 20 + 340) {
        start(AU, 0x41210, 300, 0); memcpy(code, VIP, 8); passes(found); g_late = found > 10000; install(); assert(!writes && told(0));
        play(2000); assert(word == 0x1010 && !strcmp(g_uc_off, UC_SHOWN) && told(0) && (found > 300 || check(CHECK_OK, "0x1010, the items are not hidden in this game")));
    }
    /* one byte changed at the place, each in turn; and other bytes that are neither */
    for (int i = 0; i < 8; i++) {
        start(AU, 0x41210, 300, 3); code[i] ^= 0x5A; uint8_t was[8]; memcpy(was, code, 8); start_ms = -100;
        int64_t t = clock_ms; install();
        assert(!writes && told(0) && strstr(g_uc_off, "another mod") && !memcmp(code, was, 8) && clock_ms == t + 10);   /* 120 Hz comes after it: no wait */
        play(500); assert(told(0)); word = 0x41210; play(1500); assert(told(1) && check(CHECK_WRONG, "0x41210, the items are hidden") && strstr(g_uc_off, "another mod"));
        play(60000); assert(told(1) && !writes);
    }
    /* the code still loading: the game runs on in 5 ms steps until it is there */
    start(AU, 0x41210, 300, 3); loads_ms = 100; install(); assert(!g_uc_off && writes == 1 && runs_ms < 110 && !stopped); play(2000); assert(word == 0x1010);
    /* the word's page there later than the code; or never */
    for (int ms = 5; ms < 280; ms += 25) { start(AU, 0x41210, 300, 3); bss_ms = ms; install(); assert(!g_uc_off && writes == 1 && runs_ms <= ms + 5 && !stopped); play(2000); assert(word == 0x1010 && has("it was 0x0 when the code went in") && !notes); }
    start(AU, 0x41210, 0, 3); bss_ms = 1 << 30; install(); assert(!writes && strstr(g_uc_off, "could not be read") && !stopped && told(1));
    start(AU, 0x41210, 0, 3); loads_ms = 1 << 30; install(); assert(!writes && strstr(g_uc_off, "could not be read") && !stopped && told(1));
    start(AU, 0x41210, 300, 3); write_fails = 1; install(); assert(strstr(g_uc_off, "could not be written") && told(1));
    start(AU, 0x41210, 300, 3); uc_new_game(); assert(strstr(g_uc_off, "could not be stopped"));
    start(AU, 0x41210, 300, 3); gone = 1; install(); assert(!writes && g_uc_off);
    /* the game ends at its start: the last word is in the log; not when it was told already, nor without the code */
    start(AU, 0x41210, 300, 3); install(); play(400); logged[0] = 0; uc_end(); assert(has("last seen 0x1010"));
    play(2000); logged[0] = 0; uc_end(); assert(!logged[0]);
    start(AU, 0x41210, 300, 3); g_on[me] = 0; install(); logged[0] = 0; uc_end(); assert(!logged[0]);
    puts("Uncensored: in time, too late, late load, restart, other copies, row off, other bytes, code still loading");
    return 0;
}
