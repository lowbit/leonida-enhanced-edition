/* needs: HAS_WORLD */
/* Exercise the real pollers against synthetic season and cloud data. Also
   compile with -DWEATHER_OBSERVE=1 to check that every write stays off. */
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Only the dictionary lookup is needed from the filter in this translation unit. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "colorfilter.h"
#pragma GCC diagnostic pop
#include "data_world.h"

static uint64_t g_base = 0x400000;
static int g_on[2], writes;
static int64_t timestamp;
static unsigned char weather[0x800], world[0x10000], clock_data[32], story[16];
static uint64_t unavailable;
static void *region(uint64_t a, size_t n) {
    if (a == unavailable) return NULL;
    const struct { uint64_t addr; void *data; size_t len; } blocks[] = {
        {g_base + WX_TYPES, weather, sizeof weather},
        {g_base + WF_CLOCK, clock_data, sizeof clock_data},
        {g_base + WF_FLAGS, story, sizeof story},
        {0x1000, world, sizeof world},
    };
    for (unsigned i = 0; i < sizeof blocks / sizeof *blocks; i++)
        if (n <= blocks[i].len && a - blocks[i].addr <= blocks[i].len - n)
            return (unsigned char *)blocks[i].data + (a - blocks[i].addr);
    return NULL;
}
static void put(uint64_t a, const void *p, size_t n) {
    void *dest = region(a, n);
    assert(dest);
    memcpy(dest, p, n);
}
static void u32(uint64_t a, uint32_t v) { put(a, &v, 4); }
static void u64(uint64_t a, uint64_t v) { put(a, &v, 8); }
static int cf_prd(void *ctx, uint64_t a, void *p, size_t n) {
    (void)ctx;
    void *src = region(a, n);
    if (!src) return -1;
    memcpy(p, src, n);
    return 0;
}
static int cf_pwr(void *ctx, uint64_t a, const void *p, size_t n) {
    (void)ctx;
    put(a, p, n);
    ++writes;
    return 0;
}
static int cfg_index(const char *k) { return !strcmp(k, "Rain fix"); }
static int64_t now_ms(void) { return timestamp; }
static int64_t wf_latest_save(void) { return 123; }
static int own_pin = -1;
static int wr_owned(void) { return own_pin; }
static int wr_active(void) { return own_pin >= 0; }
static char last_log[512];
static int log_lines;
static void lg(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(last_log, sizeof last_log, fmt, ap);
    va_end(ap);
    ++log_lines;
}
static void notify(const char *fmt, ...) { (void)fmt; }
/* No season code here: the payload's own rule is tested for every version. The code itself runs in test_weather_code.c. */
struct pline;
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
#define N_LINES(l) (int)(sizeof l / sizeof l[0])
__attribute__((unused)) static int lines_state(const struct pline *l, int n) { (void)l; (void)n; return S_FAIL; }
__attribute__((unused)) static int lines_write(const struct pline *l, int n, int on) { (void)l; (void)n; (void)on; assert(0); return -1; }
__attribute__((unused)) static int live_write(const struct pline *l, int n, int on) { return lines_write(l, n, on); }
__attribute__((unused)) static int game_stop(void) { assert(0); return -1; }
__attribute__((unused)) static void game_cont(void) {}
#include "weather_runtime.h"

static void decisions(void) {
    struct wf_state s;
    struct wf_sample w = {.clock = {0,28,1,2024,23,59,0,0}, .types = 168, .step = 1,
                          .want = {2,0}, .pin = -1, .target = -1};
    wf_init(&s);
    assert(wf_decide(&s, &w, 1) == WF_WAIT);
    w.clock = (struct wf_clock){0,29,1,2024,0,0,0,0};
    assert(wf_decide(&s, &w, 1) == WF_SEASON);
    wf_applied(&s, WF_SEASON);
    w.clock.minute++;
    assert(wf_decide(&s, &w, 1) == WF_WAIT);
    w.clock.year = 2023;
    assert(!wf_valid(&w));
    w.clock.year = 2024;
    w.pin = 168;
    assert(!wf_valid(&w));
    w.pin = 37;
    assert(wf_decide(&s, &w, 1) == WF_WAIT);
    assert(wf_decide(&s, &w, 2) == WF_WAIT);
    assert(s.saved_at >= 0); /* Save arrived with the clock paused. */
    w.clock.minute += 9;
    assert(wf_decide(&s, &w, 2) == WF_WAIT);
    w.clock.minute++;
    assert(wf_decide(&s, &w, 2) == WF_AFTER_SAVE);
    wf_applied(&s, WF_AFTER_SAVE);
    w.clock.minute++;
    assert(wf_decide(&s, &w, 2) == WF_WAIT);
    w.clock.minute++;
    assert(wf_decide(&s, &w, 3) == WF_WAIT);
    w.clock.minute += 11;
    assert(wf_decide(&s, &w, 3) == WF_WAIT); /* A re-pin wins over a new save. */
    w.clock.hour++;
    assert(wf_decide(&s, &w, 4) == WF_WAIT); /* Skip forgets elapsed lock time. */
    w.target = 10;
    w.hold = (int32_t)wf_seconds(&w.clock) - 2;
    w.clock.minute++;
    assert(wf_decide(&s, &w, 5) == WF_WAIT);
    w.target = -1;
    w.clock.minute++;
    assert(wf_decide(&s, &w, 5) == WF_WAIT);
    w.clock.minute++;
    assert(wf_decide(&s, &w, 5) == WF_EXPIRED);
    w.hold = 0;
    w.clock = (struct wf_clock){0,1,2,2024,0,0,0,0};
    for (int m = 0; m <= WF_STALE; m += 10) {
        w.clock.day = 1 + m / 1440;
        w.clock.hour = m / 60 % 24;
        w.clock.minute = m % 60;
        assert(wf_decide(&s, &w, 5) == (m < WF_STALE ? WF_WAIT : WF_AFTER_DAY));
    }
}

static void seasons(void) {
    struct wf_clock c = {0,22,8,2019,12,37,33,0};
    put(g_base + WF_CLOCK, &c, sizeof c);
    u32(g_base + WX_TYPES, 168);
    u32(g_base + WF_TARGET, UINT32_MAX);
    u32(g_base + WF_PINNED, UINT32_MAX);
    u32(g_base + WF_FLAGS, 32);
    u64(g_base + WF_FLAGS + 8, 0x1000);
    uint64_t bucket = 0x1000 + (wf_story[1].flag & 31) * 12;
    u32(bucket, 1234);
    u32(bucket + 12, wf_story[1].flag);
    uint32_t found;
    assert(wf_step(&found) == 1 && found == 2u);
    u32(g_base + WF_SETS - 8, 181);
    u32(g_base + WF_SETS + 8, 4);
    u64(g_base + WF_SETS, 0x2000);
    unsigned names[] = {4,2,1,0};
    for (int i = 0; i < 4; i++) {
        struct wf_set set = {.name = wf_story[names[i]].set, .n = 1, .cycles = 0x3000 + 64u*i};
        struct wf_cycle cy = {.name = wf_story[names[i]].cycle, .n = 52, .days = 0x4000};
        put(0x2000 + i * sizeof set, &set, sizeof set);
        put(set.cycles, &cy, sizeof cy);
    }
    struct wf_sample w;
    assert(!wf_sample_read(&w) && w.step == 1 && w.want.set == 2 && !w.want.cycle);
    unavailable = bucket;
    assert(wf_sample_read(&w));
    unavailable = 0;
    u32(g_base + WF_ACTIVE + 4, 1);
    assert(wf_sample_read(&w));
    u32(g_base + WF_ACTIVE + 4, 0);
    wf_reset();
    wf_tick();
    assert(!writes && !g_wf.have);
    g_on[0] = 1;
    wf_tick();
    assert(!writes && g_wf.have);
    ++c.minute;
    put(g_base + WF_CLOCK, &c, sizeof c);
    timestamp += 3000;
    wf_tick();
    assert(writes == !WEATHER_OBSERVE && !wf_sample_read(&w));
    assert(w.active.set == (WEATHER_OBSERVE ? 0 : 2));
}

/* Linear probing insert into the synthetic 32-slot flag set at 0x1000. */
static void flag_add(uint32_t flag) {
    for (uint32_t n = 0; n < 32; n++) {
        uint64_t at = 0x1000 + ((flag + n) & 31) * 12ull;
        uint32_t key;
        assert(!cf_prd(NULL, at, &key, 4));
        if (!key) { u32(at, flag); return; }
    }
    assert(0);
}
static void flags_clear(void) {
    static const unsigned char zero[32 * 12];
    put(0x1000, zero, sizeof zero);
}
static void game_tick(struct wf_clock c, int32_t pin, int32_t target, uint32_t set) {
    put(g_base + WF_CLOCK, &c, sizeof c);
    u32(g_base + WF_PINNED, (uint32_t)pin);
    u32(g_base + WF_TARGET, (uint32_t)target);
    u32(g_base + WF_ACTIVE, set);
    u32(g_base + WF_ACTIVE + 4, 0);
    timestamp += 3000;
    wf_tick();
}

/* Every story flag found, a later unreadable one, and the slot count. */
static void flag_list(void) {
    uint32_t found, slots;
    flags_clear();
    assert(wf_step(&found) == WF_STEPS && !found && wf_flag_use(&slots) == 0 && slots == 32);
    for (int i = 1; i < WF_STEPS; i++) flag_add(wf_story[i].flag);
    flag_add(0x12345678);
    assert(wf_step(&found) == 1 && found == 0x1eu);
    assert(wf_flag_use(&slots) == 5);
    unavailable = 0x1000 + (wf_story[3].flag & 31) * 12ull;
    assert(wf_step(&found) == 1 && found == (0x16u | WF_FLAGS_PARTIAL));
    unavailable = 0x1000 + (wf_story[0].flag & 31) * 12ull;
    assert(wf_step(&found) == -1); /* Unreadable before the first match. */
    unavailable = 0;
}

/* The sequence seen on 01.003.001 on 2026-12-21: title screen defaults, the
   load starting, then the save with Summer cycle 0 already active. Nothing
   to correct, nothing written, and the log names the flags and the season. */
static void live_load(void) {
    int before = writes;
    flags_clear();
    wf_reset();
    log_lines = 0;
    game_tick((struct wf_clock){0,1,0,2019,12,0,0,0}, 0, 0, 0);
    assert(strstr(last_log, "12:00 season 0/0 (Winter d74c17e3), story no matching flag (flags none, 0 of 32 slots used)"));
    game_tick((struct wf_clock){0,1,0,2019,12,3,0,0}, -1, -1, 0);
    assert(log_lines == 2 && strstr(last_log, "pin -1 target -1"));
    for (int i = 1; i < WF_STEPS; i++) flag_add(wf_story[i].flag);
    game_tick((struct wf_clock){2,17,7,2019,16,6,0,0}, -1, -1, 2);
    assert(strstr(last_log, "16:06 season 2/0 (Summer e402eeea), story Summer cycle 0 "
                            "(flags Wi1 Sp0 Sp1 Su0, 4 of 32 slots used)"));
    for (int m = 7; m < 60; m++) game_tick((struct wf_clock){2,17,7,2019,16,m,0,0}, -1, -1, 2);
    assert(writes == before && log_lines == 3 && g_wf_event == WF_WAIT);
    /* The next chapter's flag: the log shows it, and the fix waits a game
       minute for the game's own switch before it would correct. */
    flag_add(wf_story[0].flag);
    game_tick((struct wf_clock){2,17,7,2019,17,0,0,0}, -1, -1, 2);
    assert(log_lines == 4 && strstr(last_log, "story Autumn cycle 0 (flags Wi1 Sp0 Sp1 Su0 Au0"));
    assert(writes == before);
    game_tick((struct wf_clock){2,17,7,2019,17,0,30,0}, -1, -1, 2);
    assert(writes == before);
    game_tick((struct wf_clock){2,17,7,2019,17,1,0,0}, -1, -1, 2);
    assert(writes == before + !WEATHER_OBSERVE);
    assert(WEATHER_OBSERVE ? strstr(last_log, "observe only, would correct story season")
                           : strstr(last_log, "corrected story season"));
}

/* The Weather row: the player's own pin is no leftover, and the lock rules run for the row with the fix off, under the
   row's name. */
static void rows(void) {
    int before = writes;
    flags_clear();
    flag_add(wf_story[1].flag);
    g_on[0] = 0;
    own_pin = 37;
    wf_reset();
    for (int m = 0; m <= WF_STALE + 60; m += 10)          /* over a day: the row's pin stays */
        game_tick((struct wf_clock){0,1 + m / 1440,2,2020,m / 60 % 24,m % 60,0,0}, 37, -1, 2);
    assert(writes == before && g_wf.have);
    for (int m = 0; m <= WF_STALE + 60 && writes == before; m += 10)   /* a script's: released after a day */
        game_tick((struct wf_clock){0,1 + m / 1440,3,2020,m / 60 % 24,m % 60,0,0}, 24, -1, 2);
    assert(writes == before + !WEATHER_OBSERVE && !strncmp(last_log, "Weather row: ", 13));
    before = writes;
    wf_reset();                                           /* wrong season: only the fix corrects it, not the row */
    for (int m = 0; m < 10; m++) game_tick((struct wf_clock){0,1,4,2020,8,m,0,0}, -1, -1, 1);
    assert(writes == before);
    g_on[0] = 1;
    for (int m = 20; m < 30; m++) game_tick((struct wf_clock){0,1,4,2020,8,m,0,0}, -1, -1, m < 22 ? 1 : 2);
    assert(writes == before + !WEATHER_OBSERVE);
    own_pin = -1;
    g_on[0] = 0;
    game_tick((struct wf_clock){0,1,4,2020,9,0,0,0}, -1, -1, 1);
    assert(!g_wf.have);                                   /* neither: nothing is even read on */
    g_on[0] = 1;
}

static void rain(void) {
    writes = 0;
    assert(rf_cloud(0x6c98f28eu, 0.8f) == RF_RAIN_CLOUD);
    assert(rf_cloud(0x6c98f28eu, 0.799f) == RF_OVERCAST_CLOUD);
    assert(rf_cloud(0x6c98f28eu, NAN) == 0x6c98f28eu);
    assert(rf_cloud(0x6c98f28eu, 0.0f) == 0x6c98f28eu);
    assert(rf_cloud(0x6c98f28eu, 2.0f) == 0x6c98f28eu);
    assert(rf_cloud(1234, 1.0f) == 1234);
    u32(g_base + WX_TYPES, 5);
    u32(g_base + WX_TYPES + 4, 3);
    u64(g_base + WX_TYPES + 0x38, 0x4000);
    u64(g_base + RF_RECS, 0x5000);
    u32(0x5000, RF_OVERCAST_CLOUD);
    u32(0x5170, RF_RAIN_CLOUD);
    u32(0x52e0, 0x6c98f28eu);
    struct rf_type t[5] = {
        {.name=11, .cloud=0x5000}, {.name=12, .modifier=100, .cloud=0x5170},
        {.name=13, .modifier=100, .cloud=0x52e0}, {.name=14, .modifier=101, .cloud=0x52e0},
        {.name=15, .cloud=0x52e0}
    };
    put(0x4000, t, sizeof t);
    u32(g_base + RF_REMAP, 2);
    u64(g_base + RF_REMAP + 4, 0x6000);
    const struct rf_name names[] = {{RF_OVERCAST_NAME,11}, {RF_RAIN_NAME,12}};
    put(0x6000, names, sizeof names);
    u64(g_base + CF_DICT_PTR, 0x7000);
    u32(g_base + CF_DICT_N, 2);
    u32(g_base + RF_MOD_N, 1);
    u32(g_base + RF_MOD_MAP, 101);
    u32(g_base + RF_MOD_MAP + 4, 102);
    for (unsigned i = 0; i < 2; i++) {
        u32(0x7000 + i*16, 100 + i*2);
        u64(0x7008 + i*16, 0x8000 + i*256);
        u32(0x8004 + i*256, 1);
        u64(0x8008 + i*256, 0x9000 + i*256);
        struct cf_prm p = {RF_RAIN_VAR == 504 ? 500 : 504,   /* the other version's number */ i ? 0.4f : 1.0f, 0.0f};
        put(0x9000 + i*256, &p, sizeof p);
    }
    rf_reset();
    g_on[1] = 1;
    rain_tick();
    timestamp += 5000;
    rain_tick();
    assert(writes == 0); /* A wrong rain ID must fail donor verification. */
    u32(0x9000, RF_RAIN_VAR);
    u32(0x9100, RF_RAIN_VAR);
    u32(0x5170, RF_OVERCAST_CLOUD);
    timestamp += 5000;
    rain_tick();
    assert(writes == 0);
    u32(0x5170, RF_RAIN_CLOUD);
    u32(0x8048, 0x80);
    timestamp += 5000;
    rain_tick();
    assert(writes == 0);
    u32(0x8048, 0);
    timestamp += 5000;
    rain_tick();
    assert(writes == (WEATHER_OBSERVE ? 0 : 2));
    assert(!cf_prd(NULL, 0x4000, t, sizeof t));
    assert(t[2].cloud == (WEATHER_OBSERVE ? 0x52e0 : 0x5170));
    assert(t[3].cloud == (WEATHER_OBSERVE ? 0x52e0 : 0x5000));
    assert(t[4].cloud == 0x52e0);
    timestamp += 70000;
    rain_tick();
    assert(writes == (WEATHER_OBSERVE ? 0 : 2));
    u64(0x4000 + 2 * sizeof *t + 0x28, 0x52e0);
    timestamp += 5000;
    rain_tick();
    assert(writes == (WEATHER_OBSERVE ? 0 : 3));
    /* switched off live: a redirect the game refilled stays, ours goes back */
    u64(0x4000 + 3 * sizeof *t + 0x28, 0x52e0);
    assert(!rf_undo());
    assert(writes == (WEATHER_OBSERVE ? 0 : 4));
    assert(!cf_prd(NULL, 0x4000, t, sizeof t));
    assert(t[2].cloud == 0x52e0 && t[3].cloud == 0x52e0 && t[4].cloud == 0x52e0);
    assert(!rf_undo() && writes == (WEATHER_OBSERVE ? 0 : 4));   /* nothing left to put back */
}
int main(void) {
    se_reset();
    decisions();
    seasons();
    flag_list();
    live_load();
    rows();
    rain();
    printf("Weather and rain checks passed (observe = %d)\n", WEATHER_OBSERVE);
    return 0;
}
