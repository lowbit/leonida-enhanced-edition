/* needs: HAS_WORLD */
/* The Weather and Time of Day rows against a simulated game: its weather state, its season tables, and what
   asm/weather_req.asm does with a request. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"

static uint64_t g_base = 0x400000;
static int g_own = 1, g_on[48], hooked, hook_bad, write_bad, logs, live_writes, writes, notes;
static char last_note[256];
static unsigned char weather[0x800], clock_data[32], story[16], box[0x40], vals[0x100], heap[0x8000];
static void *region(uint64_t a, size_t n) {
    const struct { uint64_t addr; void *data; size_t len; } blocks[] = {
        {g_base + WX_TYPES, weather, sizeof weather}, {g_base + WF_CLOCK, clock_data, sizeof clock_data},
        {g_base + WF_FLAGS, story, sizeof story}, {g_base + 0xE818600u, box, sizeof box},
        {g_base + OWNTOG_VAL_0, vals, sizeof vals}, {0x1000, heap, sizeof heap},
    };
    for (unsigned i = 0; i < sizeof blocks / sizeof *blocks; i++)
        if (n <= blocks[i].len && a - blocks[i].addr <= blocks[i].len - n)
            return (unsigned char *)blocks[i].data + (a - blocks[i].addr);
    return NULL;
}
static void put(uint64_t a, const void *p, size_t n) { void *d = region(a, n); assert(d); memcpy(d, p, n); }
static void i32(uint32_t rva, int32_t v) { put(g_base + rva, &v, 4); }
static int32_t get(uint32_t rva) { int32_t v; void *s = region(g_base + rva, 4); assert(s); memcpy(&v, s, 4); return v; }
static void u64(uint64_t a, uint64_t v) { put(a, &v, 8); }
static int cf_prd(void *c, uint64_t a, void *p, size_t n) { (void)c; void *s = region(a, n); if (!s) return -1; memcpy(p, s, n); return 0; }
static int cf_pwr(void *c, uint64_t a, const void *p, size_t n) { (void)c; put(a, p, n); writes++; return 0; }
static int cfg_index(const char *k) { return !strcmp(k, "Rain fix"); }
static int64_t now_ms(void) { return 0; }
static int64_t wf_latest_save(void) { return 0; }
static void lg(const char *f, ...) { (void)f; logs++; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); notes++; }
static uint32_t joaat_l(const char *s) { uint32_t h = 0; for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static int row_here(uint32_t rva, uint32_t key) { (void)rva; (void)key; return 1; }
static int live_state(const struct pline *l, int n) { assert(l == gWR && n == N_LINES(gWR)); return hook_bad ? -1 : hooked; }
static int live_write(const struct pline *l, int n, int on) { (void)l; (void)n; if (write_bad) return -1; hooked = on; live_writes++; return 0; }
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
static int lines_state(const struct pline *l, int n) { (void)l; (void)n; return S_MIXED; }   /* no season code here */
static int lines_write(const struct pline *l, int n, int on) { (void)l; (void)n; (void)on; assert(0); return -1; }
static int game_stop(void) { assert(0); return -1; }
static void game_cont(void) {}
#include "world_rows.h"
#pragma GCC diagnostic pop

#define TYPES 46
#define PIN    WF_PINNED
#define ROW_WX OWNTOG_VAL_46
#define ROW_TD OWNTOG_VAL_47
static int sched = 19;                          /* the type the season's schedule has now */
static struct wf_clock now_c;
static void game(void) {                        /* one weather update: the request hook, then the game's own rules */
    struct wr_box b;
    memcpy(&b, box, sizeof b);
    if (hooked && b.req == 1) {
        if (get(PIN) == b.expect && get(WF_TARGET) == -1 && b.type < TYPES) {
            i32(WR_CUR, b.type); i32(WR_CUR + 4, b.type); i32(PIN, b.type); i32(WF_HOLD, 0); i32(WR_BLEND, -1); i32(WR_BLEND + 4, -1);
            b.owned = (uint32_t)b.type + 1; b.sets++;
        } else b.refused++;
        b.req = 0;
    } else if (hooked && b.req == 2) {
        if (get(PIN) == (int32_t)b.owned - 1) i32(PIN, -1);
        b.owned = b.req = 0;
    }
    if (hooked && b.time) { now_c.hour = (int32_t)b.time - 1; now_c.minute = now_c.second = 0; b.time = 0; }
    memcpy(box, &b, sizeof b);
    now_c.second += 29; if (now_c.second > 59) { now_c.second -= 60; now_c.minute++; } if (now_c.minute > 59) { now_c.minute = 0; now_c.hour = (now_c.hour + 1) % 24; }
    put(g_base + WF_CLOCK, &now_c, sizeof now_c);
    if (get(WR_OVER) >= 0) { i32(WR_CUR, get(WR_OVER)); i32(WR_CUR + 4, get(WR_OVER)); }
    else if (get(PIN) < 0) { i32(WR_CUR, sched); i32(WR_CUR + 4, sched); }
}
static void run(int seconds) { while (seconds--) { world_tick(); game(); } }
static int sky(void) { return get(WR_CUR); }
static void fresh(void) {
    static const uint8_t pick[18] = { 0, 21, 19, 26, 27, 31, 32, 22, 24, 40, 37, 36, 35, 43, 44, 45, 13, 14 };
    memset(weather, 0, sizeof weather); memset(box, 0, sizeof box); memset(vals, 0, sizeof vals); memset(heap, 0, sizeof heap);
    hooked = hook_bad = write_bad = live_writes = writes = notes = logs = 0; sched = 19;
    now_c = (struct wf_clock){0,17,7,2019,16,0,0,0};
    put(g_base + WF_CLOCK, &now_c, sizeof now_c);
    i32(WX_TYPES, TYPES); i32(WX_TYPES + 4, 25); u64(g_base + WX_TYPES + 0x38, 0x1000);
    for (int v = 1; v < 18; v++) { uint32_t h = joaat_l(WR_KEY[v]); put(0x1000 + pick[v] * 0x38ull, &h, 4); }
    i32(PIN, -1); i32(WF_TARGET, -1); i32(WR_BLEND, -1); i32(WR_BLEND + 4, -1); i32(WR_OVER, -1);
    i32(WR_CUR, sched); i32(WR_CUR + 4, sched);
    i32(WF_SETS - 8, 181); i32(WF_SETS + 8, 4); u64(g_base + WF_SETS, 0x3000);
    static const uint32_t set[4] = { 0x3eac282a, 0x6a4fdbc9, 0x91f6d955, 0x6c51f409 };
    static const uint32_t cyc[4][2] = { {0xb0dcb669, 0xd74c17e3}, {0x011cfbc6, 0x6f9d6d8a}, {0xe402eeea, 0x968b63d3}, {0xb0f34e0c, 0x2f8a57a0} };
    for (unsigned i = 0; i < 4; i++) {
        struct wf_set s = { .name = set[i], .n = 2, .cycles = 0x3100 + 0x80 * i };
        put(0x3000 + i * sizeof s, &s, sizeof s);
        for (unsigned k = 0; k < 2; k++) { struct wf_cycle c = { .name = cyc[i][k], .n = 52, .days = 0x4000 }; put(s.cycles + k * sizeof c, &c, sizeof c); }
    }
    uint32_t n = 32; put(g_base + WF_FLAGS, &n, 4); u64(g_base + WF_FLAGS + 8, 0x5000);
    put(0x5000 + (wf_story[1].flag & 31) * 12, &wf_story[1].flag, 4);   /* story: Summer cycle 0 */
    i32(WF_ACTIVE, 2);
    world_reset();
}

static void weather_rows(void) {
    fresh(); run(20);
    assert(!hooked && !live_writes && !writes);           /* rows at 0: nothing is written, no hook */
    i32(ROW_WX, 5); run(1); i32(ROW_WX, 9); run(1); i32(ROW_WX, 13); run(3);
    assert(sky() == 43 && get(PIN) == 43 && ((struct wr_box *)box)->sets == 1);   /* only the one it stopped at */
    run(1); assert(!strcmp(last_note, "Weather: Thunderstorm"));
    run(5000); assert(((struct wr_box *)box)->sets == 1 && live_writes == 1);     /* it stays, without asking again */

    i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24);   /* a mission pins fog */
    run(600); assert(sky() == 24 && get(PIN) == 24 && notes == 2);
    i32(ROW_WX, 11); run(60); assert(sky() == 24 && notes == 3);   /* another pick waits too, said once more */
    i32(PIN, -1); run(2); assert(sky() == 19);            /* the mission lets go: a moment for its next command */
    run(5); assert(sky() == 36);

    i32(WF_TARGET, 27); run(20); i32(PIN, 27); i32(WR_CUR, 27); i32(WR_CUR + 4, 27); i32(WF_TARGET, -1);   /* faded in */
    run(60); assert(sky() == 27);
    i32(PIN, -1); run(8); assert(sky() == 36);
    i32(WR_OVER, 22); run(60); assert(sky() == 22 && ((struct wr_box *)box)->sets == 3);   /* scripted override */
    i32(WR_OVER, -1); run(6); assert(sky() == 36 && ((struct wr_box *)box)->sets == 4);    /* pin ours, sky not: again */

    i32(PIN, -1); i32(WF_DAYOFS, 5); sched = 31;          /* a script moves the day to one with overcast */
    run(30); assert(sky() == 31);
    sched = 26; run(8); assert(sky() == 36);              /* until the schedule moves on */
    i32(PIN, -1); i32(WF_DAYOFS, 0); now_c.hour = 2; sched = 21;   /* a load: other clock, other offset, no lock */
    run(6); assert(sky() == 36);

    i32(ROW_WX, 0); run(4);
    assert(get(PIN) == -1 && sky() == 21 && !hooked && !((struct wr_box *)box)->owned);   /* off: all gone */

    fresh(); i32(ROW_WX, 13); run(5); world_reset(); run(10);   /* payload restart: the pin is known as ours */
    assert(((struct wr_box *)box)->sets == 1 && sky() == 43);
    i32(PIN, 24); i32(WR_CUR, 24); i32(WR_CUR + 4, 24); i32(ROW_WX, 0); run(5);   /* off during a mission: its lock stays */
    assert(get(PIN) == 24 && !((struct wr_box *)box)->owned && !hooked);

    fresh(); i32(WF_TARGET, 3); i32(ROW_WX, 1); run(5); assert(!hooked && sky() == 19);   /* picked during a transition */
    i32(WF_TARGET, -1); run(6); assert(sky() == 21);

    fresh(); hook_bad = 1; i32(ROW_WX, 4); run(5);        /* another mod's bytes at the site: refused, row back to 0 */
    assert(!get(ROW_WX) && sky() == 19 && !live_writes && notes == 1);
    fresh(); hook_bad = 1; logs = 0; run(100);            /* another mod's hook there and every row at 0: not our business */
    assert(!logs && !writes);
    fresh(); i32(ROW_WX, 4); run(5); write_bad = 1; logs = 0; i32(ROW_WX, 0); run(100);   /* ours cannot go out: said once */
    assert(hooked && logs == 3);
    write_bad = 0; run(2); assert(!hooked);

    fresh(); put(0x1000 + 13 * 0x38, "none", 4);          /* a game without Hail: said once, the row goes back */
    i32(ROW_WX, 13); run(5); i32(ROW_WX, 16); run(5);
    assert(!get(ROW_WX) && notes == 2 && strstr(last_note, "Hail: not available") && sky() == 19 && !hooked);

    fresh(); i32(ROW_WX, 13); run(5); assert(notes == 1); /* set again and again: announced once */
    for (int i = 0; i < 20; i++) { i32(WR_CUR, 19); run(4); }
    assert(notes == 1 && ((struct wr_box *)box)->sets > 10);

    fresh(); i32(ROW_WX, 13); run(5);                     /* a request refused with the same type still owned: not done */
    i32(WR_CUR, 19); world_tick(); world_tick(); world_tick(); world_tick();
    assert(((struct wr_box *)box)->req == 1);
    i32(PIN, 24); game(); logs = 0; world_tick(); assert(((struct wr_box *)box)->refused == 1 && logs && notes == 2 && !strstr(last_note, "Weather: Thunderstorm"));
}
static void clock_rows(void) {
    fresh(); i32(ROW_TD, 7); run(1); i32(ROW_TD, 3); run(3);
    assert(now_c.hour == 3 && now_c.minute < 5 && !hooked);
    run(300); assert(now_c.hour > 4);                     /* set once, then it runs on */
    now_c.hour = 12; world_reset(); run(5); assert(now_c.hour == 12);   /* payload restart: not again */
    i32(ROW_TD, 0); run(5); assert(now_c.hour == 12);
    i32(ROW_TD, 24); run(3); assert(get(ROW_TD) == 23 && now_c.hour == 23);   /* past the end of the slider */
}
int main(void) {
    weather_rows();
    clock_rows();
    puts("World row checks passed");
    return 0;
}
