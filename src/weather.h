/* Story seasons and stale weather locks, based on gta6weather (GPL-3.0).
   Each decision uses one complete, consistent sample from the same game. */
#ifndef LEONIDA_WEATHER_H
#define LEONIDA_WEATHER_H
#include "data_world.h"

#include <stdint.h>
#include <string.h>

#define WF_STALE (24 * 60)
#define WF_SAVE_GRACE 10
#define WF_JUMP 15
#define WF_SEASONS 4
#define WF_STEPS 5

/* VI-Patch's story flags in descending progress order. These are names,
   independent of the order of the live set and cycle arrays. The tag is
   only for the log line that lists every story flag found. */
static const struct { uint32_t flag, set, cycle; const char *name, *tag; } wf_story[WF_STEPS] = {
    {0x98175b29, 0x6c51f409, 0xb0f34e0c, "Autumn cycle 0", "Au0"},
    {0x47b03a5c, 0x91f6d955, 0xe402eeea, "Summer cycle 0", "Su0"},
    {0x35c1167e, 0x6a4fdbc9, 0x6f9d6d8a, "Spring cycle 1", "Sp1"},
    {0x63f7f2eb, 0x6a4fdbc9, 0x011cfbc6, "Spring cycle 0", "Sp0"},
    {0x01612dbb, 0x3eac282a, 0xd74c17e3, "Winter cycle 1", "Wi1"},
};
/* Our season code runs in the game (season.h): it sets the season, whatever the day offset is, and the payload only asks
   it to look again. Always 0 on a version without that code. */
static int g_se_in;
#define WF_IN_GAME (IS_HERE(gSE) && g_se_in)

/* Bit WF_STEPS of wf_sample.flags: a flag after the first match could not be read. */
#define WF_FLAGS_PARTIAL (1u << WF_STEPS)

struct wf_clock { int32_t weekday, day, month, year, hour, minute, second, ms; };
struct wf_pair { uint32_t set, cycle; };
struct wf_sample {
    struct wf_clock clock;
    struct wf_pair active, want;
    int32_t step, pin, target, hold, offset;
    float fraction;
    uint32_t types;
    /* Not used by wf_decide: every story flag found (bit i for wf_story[i])
       and the names of the active set and cycle. */
    uint32_t flags, set_name, cycle_name;
};
struct wf_state {
    struct wf_sample prev;
    int have, pending, keep, released;
    int moved;                    /* the active season changed since the load or the last story step; for the log */
    int64_t last_save, saved_at, pin_at, release_at, loaded_at;
};

static void wf_init(struct wf_state *s) {
    memset(s, 0, sizeof *s);
    s->keep = s->released = -1;
    s->last_save = s->saved_at = -1;
}
static int wf_same(struct wf_pair a, struct wf_pair b) {
    return a.set == b.set && a.cycle == b.cycle;
}
static int wf_valid(const struct wf_sample *w) {
    const struct wf_clock *c = &w->clock;
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (c->year < 1970 || c->year > 2038 || c->month < 0 || c->month >= 12) return 0;
    int leap = c->month == 1 && c->year % 4 == 0 && (c->year % 100 != 0 || c->year % 400 == 0);
    return c->day >= 1 && c->day <= days[c->month] + leap &&
           c->hour >= 0 && c->hour < 24 && c->minute >= 0 && c->minute < 60 &&
           c->second >= 0 && c->second < 60 && c->ms >= 0 && c->ms < 1000 &&
           w->types && w->types <= 512 && w->pin >= -1 && w->pin < (int)w->types &&
           w->target >= -1 && w->target < (int)w->types && w->hold >= 0 &&
           w->step >= 0 && w->step <= WF_STEPS && w->active.set < WF_SEASONS &&
           w->want.set < WF_SEASONS && w->offset >= -366 && w->offset <= 366 &&
           w->fraction >= -1.0f && w->fraction <= 1.0f;
}
static int64_t wf_seconds(const struct wf_clock *c) {
    int64_t y = c->year - (c->month < 2), m = c->month + 1, era = y / 400;
    int64_t yoe = y - era * 400, doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + c->day - 1;
    int64_t days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return days * 86400 + c->hour * 3600 + c->minute * 60 + c->second;
}

enum wf_action { WF_WAIT, WF_EXPIRED, WF_AFTER_SAVE, WF_AFTER_DAY, WF_SEASON };

/* Wait for a running clock and a stable story before changing season. Script
   transitions, held weather and an explicit day offset take precedence. */
static enum wf_action wf_decide(struct wf_state *s, const struct wf_sample *w, int64_t save) {
    if (!wf_valid(w)) { wf_init(s); return WF_WAIT; }
    int64_t sec = wf_seconds(&w->clock), min = sec / 60;
    struct wf_sample p = s->prev;
    int64_t dt = s->have ? sec - wf_seconds(&p.clock) : 0;
    int load = !s->have || dt < 0 || dt > WF_JUMP * 60;
    int changed = load || p.step != w->step || !wf_same(p.want, w->want);
    int saved = !load && s->last_save > 0 && save > s->last_save;
    if (load || save > s->last_save) s->last_save = save;
    if (load) s->keep = s->released = -1;
    if (changed) {
        s->pending = w->step < WF_STEPS;
        s->loaded_at = sec;
        s->moved = 0;
    } else if (!wf_same(p.active, w->active)) {
        s->pending = 0; /* The game changed season after the story settled. */
        s->moved = 1;
    }
    s->prev = *w;
    s->have = 1;
    if (wf_same(w->active, w->want)) s->pending = 0;

    int held = w->hold != 0 || w->target >= 0;
    int fresh_pin = changed || p.pin != w->pin || p.target >= 0 || p.hold != 0;
    if (held || w->pin < 0 || fresh_pin) {
        s->keep = -1;
        s->pin_at = min;
        s->saved_at = -1;
    }
    /* A manual save may arrive while the menu has stopped the clock.
       Remember it, but count only the game minutes after time resumes. */
    if (!held && w->pin >= 0) {
        if (w->pin == s->released && min - s->release_at < WF_STALE) s->keep = w->pin;
        if (s->keep != w->pin && saved && !fresh_pin) s->saved_at = min;
    }
    if (changed || dt <= 0) return WF_WAIT;
    if (w->target >= 0) return WF_WAIT;
    if (w->hold > 0) {
        /* Give the game a chance to clear its own expired hold first. */
        if (p.hold == w->hold && p.offset == w->offset && p.target < 0 &&
            w->hold < wf_seconds(&p.clock) + 86400LL * p.offset) return WF_EXPIRED;
        return WF_WAIT;
    }
    if (w->pin < 0) {
        if (s->pending && sec - s->loaded_at >= 60 && (WF_IN_GAME || (!w->offset && !w->fraction)))
            return WF_SEASON;
        return WF_WAIT;
    }
    if (s->saved_at >= 0 && min - s->saved_at >= WF_SAVE_GRACE) return WF_AFTER_SAVE;
    return min - s->pin_at >= WF_STALE ? WF_AFTER_DAY : WF_WAIT;
}

/* Only acknowledge changes the game actually accepted. A rapid re-pin is
   deliberate, so the shorter save rule stays off until that pin ends. */
static void wf_applied(struct wf_state *s, enum wf_action action) {
    if (action == WF_SEASON) s->pending = 0;
    if (action == WF_AFTER_SAVE || action == WF_AFTER_DAY) {
        s->released = s->keep == s->prev.pin ? -1 : s->prev.pin;
        s->release_at = wf_seconds(&s->prev.clock) / 60;
        s->prev.pin = s->keep = -1;
    }
}

#define RF_RAIN_NAME 0x54a69840u
#define RF_OVERCAST_NAME 0xbb898d2du
#define RF_RAIN_CLOUD 0xd1171f87u
#define RF_OVERCAST_CLOUD 0x147a144fu
static int rf_dry(uint32_t cloud) {
    return cloud == 0xa2db479fu || cloud == 0x6c98f28eu ||
           cloud == 0x40ef5bd1u || cloud == 0x591dc3dau;
}
static uint32_t rf_cloud(uint32_t from, float rain) {
    if (!rf_dry(from) || !(rain > 0 && rain <= 1)) return from;
    return rain >= 0.8f ? RF_RAIN_CLOUD : RF_OVERCAST_CLOUD;
}
#endif
