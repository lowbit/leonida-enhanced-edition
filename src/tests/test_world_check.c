/* needs: HAS_WORLD */
/* The CHECK notes of the world options (world.h): a script's weather, a load and a search are told as such, and only what
   stays wrong is WRONG. The states are those weather_runtime.h, water_sun.h and world_rows.h keep. */
#define _DEFAULT_SOURCE
#include <assert.h>
#include <dirent.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
static uint64_t g_base = 0x400000;
static uint8_t *image, table[0x4000];
static int g_own = 1, g_own_pending, g_on[48], g_pid = 1;
static char g_gta_title[16];
static int64_t clock_ms = 100000;
static int phys_rw(uint64_t a, void *b, size_t n, int wr) {
    assert(!wr);                                               /* the CHECK only reads */
    if (a >= 0x1000 && a + n <= 0x1000 + sizeof table) memcpy(b, table + (a - 0x1000), n);
    else if (a >= g_base && a + n <= g_base + 0xE840000) memcpy(b, image + (a - g_base), n);
    else return -1;
    return 0;
}
static int cf_prd(void *c, uint64_t a, void *b, size_t n) { (void)c; return phys_rw(a, b, n, 0); }
static int cf_pwr(void *c, uint64_t a, const void *b, size_t n) { (void)c; return phys_rw(a, (void *)(uintptr_t)b, n, 1); }
static int cfg_index(const char *name) { for (int i = 0; i < (int)(sizeof GROUPS / sizeof GROUPS[0]); i++) if (!strcmp(GROUPS[i].name, name)) return i; return -1; }
static int64_t now_ms(void) { return clock_ms; }
static int64_t gta_age_ms(void) { return clock_ms; }
static int own_gone(int pid) { (void)pid; return 0; }
static void lg(const char *f, ...) { (void)f; }
static void notify(const char *f, ...) { (void)f; }
static uint32_t joaat_l(const char *s) { return (uint32_t)strlen(s); }
static int row_here(uint32_t rva, uint32_t key) { (void)rva; (void)key; return 1; }
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int hexb(const char *h, uint8_t *o, int max) { (void)h; memset(o, 0, (size_t)max); return max; }
static int live_state(const struct pline *l, int n) { (void)l; (void)n; return 0; }
static int live_write(const struct pline *l, int n, int on) { (void)l; (void)n; (void)on; abort(); }
static int lines_state(const struct pline *l, int n) { (void)l; (void)n; return S_FAIL; }
static int lines_write(const struct pline *l, int n, int on) { (void)l; (void)n; (void)on; abort(); }
static int game_stop(void) { abort(); }
static void game_cont(void) {}
#include "log_check.h"
#include "world.h"
#pragma GCC diagnostic pop

static void word(uint32_t rva, int32_t v) { memcpy(image + rva, &v, 4); }
static int is(const char *name, int verdict, const char *text) {
    world_check();
    const struct check_note *c = check_find(name, 0);
    if (c && c->ok == verdict && strstr(c->text, text)) return 1;
    fprintf(stderr, "%s: %d \"%s\", not %d \"%s\"\n", name, c ? c->ok : -1, c ? c->text : "", verdict, text);
    return 0;
}
static struct wf_clock clock_now = {0,17,7,2019,16,0,0,0};
static void tick(void) { clock_now.minute = (clock_now.minute + 1) % 60; memcpy(image + WF_CLOCK, &clock_now, sizeof clock_now); }
static void looks(int n) { while (n--) { tick(); world_check(); } }
static void paused(int n) { while (n--) world_check(); }                       /* the game's clock stands still */

static void season(void) {
    struct wf_sample *w = &g_wf.prev;
    g_on[cfg_index("Weather fix")] = 1;
    world_new_game(); assert(is("Weather fix", CHECK_WAITS, "no clock"));      /* a load screen */
    looks(100); assert(is("Weather fix", CHECK_WRONG, "no clock"));
    /* Summer in the story, Autumn in the game: another of the story's seasons */
    struct wf_sample s = { .clock = {0,17,7,2019,16,0,0,0}, .active = {3,0}, .want = {2,0}, .step = 1, .pin = -1, .target = -1, .types = 46,
                           .set_name = wf_story[0].set, .cycle_name = wf_story[0].cycle };
#define AGAIN() (world_new_game(), wf_decide(&g_wf, &s, 0))
    AGAIN(); assert(is("Weather fix", CHECK_WAITS, "not the story's season: waits for one minute of game time after a load"));
    w->clock.minute = 30; assert(is("Weather fix", CHECK_WAITS, "put right in a moment"));
    paused(500); assert(is("Weather fix", CHECK_WAITS, "put right in a moment"));   /* paused before the correction */
    looks(11);
    assert(is("Weather fix", CHECK_WRONG, "day offset 0, pin -1"));            /* long after the load and nothing explains it */
    static const struct { int32_t pin, target, hold; const char *why; } HELD[] = {
        { 24, -1, 0, "a script holds the weather" }, { -1, 27, 0, "a script is changing the weather" }, { -1, -1, 99, "holds the weather for a while" } };
    for (unsigned i = 0; i < sizeof HELD / sizeof *HELD; i++) {                /* however long a mission holds it */
        AGAIN(); w->clock.minute = 30; w->pin = HELD[i].pin; w->target = HELD[i].target; w->hold = HELD[i].hold;
        looks(500); assert(is("Weather fix", CHECK_WAITS, HELD[i].why));
        w->pin = w->target = -1; w->hold = 0; assert(is("Weather fix", CHECK_WAITS, "put right in a moment"));   /* it let go: the next sample corrects it */
    }
    AGAIN(); w->cycle_name = 0x12345678; looks(500); assert(is("Weather fix", CHECK_WAITS, "a season of its own"));
    AGAIN(); w->clock.minute = 30; w->offset = 3; looks(500);
    assert(is("Weather fix", CHECK_WAITS, "waits, the game has moved the day"));
    /* the story settled with the right season, then the game takes another one: left alone by design */
    struct wf_sample r = s; r.active = r.want; r.set_name = wf_story[1].set; r.cycle_name = wf_story[1].cycle;
    world_new_game(); wf_decide(&g_wf, &r, 0); looks(20); assert(is("Weather fix", CHECK_OK, "Summer cycle 0") && !strstr(check_find("Weather fix", 0)->text, "not the"));
    s.clock.minute = 2; wf_decide(&g_wf, &s, 0); looks(500); assert(is("Weather fix", CHECK_WAITS, "the game changed it itself after the load"));
    AGAIN(); s.clock.minute = 4; assert(wf_decide(&g_wf, &s, 0) == WF_SEASON); wf_applied(&g_wf, WF_SEASON);
    assert(is("Weather fix", CHECK_WAITS, "put right in a moment"));           /* just written, not sampled again yet */
    looks(11); assert(is("Weather fix", CHECK_WRONG, "story Summer"));         /* the game did not take it */
    s.step = WF_STEPS; AGAIN(); assert(is("Weather fix", CHECK_OK, "story unknown"));
}
static void rain(void) {
    g_on[cfg_index("Rain fix")] = 1;
    world_new_game(); assert(is("Rain fix", CHECK_WAITS, "not there yet")); looks(100); assert(is("Rain fix", CHECK_WRONG, "not there yet"));
    world_new_game(); g_rf_reported = 3; g_rf_key.types = 0x1000; g_rf_key.nt = 40;
    assert(is("Rain fix", CHECK_OK, "no weather type had to be changed"));     /* a payload restart */
    uint64_t ours = 0x7777;
    for (int i = 0; i < 24; i++) { uint64_t at = 0x1000 + (uint64_t)i * 0x38 + 0x28; memcpy(table + (at - 0x1000), &ours, 8); rf_undo_note(at, 1, ours); }
    assert(is("Rain fix", CHECK_OK, "24 of the 24"));
    memset(table, 0, 0x38 * 4); assert(is("Rain fix", CHECK_WAITS, "20 of the 24")); looks(20); assert(is("Rain fix", CHECK_WRONG, "20 of the 24"));
    g_wc_late.rain = 0; memset(table, 0, sizeof table); g_rf_nundo = 0; g_rf_left = 24;   /* none of its writes worked */
    assert(is("Rain fix", CHECK_WAITS, "0 of the 0 weather types this run changed hold our cloud, 24 could not be read or written, the rest is written again"));
    looks(20); assert(is("Rain fix", CHECK_WRONG, "24 could not be read or written"));
    g_rf_left = 0; assert(is("Rain fix", CHECK_OK, "no weather type"));
    rf_undo_note(0x1028, 1, ours); g_rf_left = 1; memcpy(table + 0x28, &ours, 8);   /* only some */
    assert(is("Rain fix", CHECK_WAITS, "1 of the 1 weather types this run changed hold our cloud, 1 could not"));
    g_rf_left = 0; assert(is("Rain fix", CHECK_OK, "1 of the 1"));
    g_rf_key.types = 0x3000; assert(is("Rain fix", CHECK_OK, "no weather type"));   /* the game has new tables, the old places say nothing */
}
static void water(void) {
    g_on[cfg_index("Water sun fix")] = 1;
    world_new_game(); assert(is("Water sun fix", CHECK_WAITS, "searching for the water shaders, 0"));
    g_ws_tries = WS_TELL - 1; g_ws_n = 3; assert(is("Water sun fix", CHECK_WAITS, "searching"));
    g_ws_tries = WS_TELL; assert(is("Water sun fix", CHECK_WRONG, "not in this game"));
    g_ws_done = 1; g_ws_n = 4; assert(is("Water sun fix", CHECK_OK, "4 shader place(s)"));
    g_ws_done = g_ws_tries = 0; assert(is("Water sun fix", CHECK_WAITS, "searching"));   /* a shader moved */
    g_own = 0; g_own_pending = 1; assert(is("Water sun fix", CHECK_WAITS, "not made yet"));
    g_own_pending = 0; assert(is("Water sun fix", CHECK_WRONG, "is not made")); g_own = 1;
}
static void weather(void) {
    struct wr_box b = { .req = 1, .type = 43 };
    world_new_game(); word(WF_PINNED, -1); assert(is("Weather", CHECK_OK, "the game's weather, pin -1"));
    g_wr_row.used = 13;                                        /* picked in the pause menu: the game's clock stands still */
    memcpy(image + WR_BOX, &b, sizeof b);
    paused(500); assert(is("Weather", CHECK_WAITS, "Thunderstorm, pin -1, asked, the game has not taken it yet"));
    looks(12);
    assert(is("Weather", CHECK_WRONG, "has not taken it"));    /* it runs and does not take it */
    b.req = 0; b.owned = 44; memcpy(image + WR_BOX, &b, sizeof b); word(WF_PINNED, 43); assert(is("Weather", CHECK_OK, "Thunderstorm, pin 43"));
    word(WF_PINNED, 24); g_wr_busy = 1;
    looks(40);
    assert(is("Weather", CHECK_WAITS, "the game sets its own now"));
    word(WF_PINNED, -1); g_wr_busy = 0; assert(is("Weather", CHECK_WAITS, "not in yet"));   /* the script let go: back in 3 s */
}
int main(void) {
    assert((image = calloc(1, 0xE840000)));
    season(); rain(); water(); weather();
    puts("CHECK of the world options: season, rain, water and weather row");
    return 0;
}
