/* The season and rain checks on the running game. Included by vipatch.c after the color filter.
   WEATHER_OBSERVE reports intended changes without writing any of them. */
#ifndef LEONIDA_WEATHER_RUNTIME_H
#define LEONIDA_WEATHER_RUNTIME_H

#include <stddef.h>
#include <stdio.h>
#include "weather.h"
#ifndef WEATHER_OBSERVE
#define WEATHER_OBSERVE 0
#endif

static int64_t wf_latest_save(void);
static int wr_owned(void);      /* world_rows.h: the type the Weather row pinned, -1 none */
static int wr_active(void);     /* the Weather row is set */
static int g_wf_logged;
static int64_t g_wf_at;
static struct wf_state g_wf;
static enum wf_action g_wf_event;

#include "season.h"

static void wf_reset(void) {
    wf_init(&g_wf);
    g_wf_at = 0;
    g_wf_logged = 0;
    g_wf_event = WF_WAIT;
}

/* Story table lookup follows the game's 12-byte entries and linear probing
   (0x3BEB65 in 01.003.001, the same loop as 0x3E6371 in 01.002.001): count
   at WF_FLAGS, entries at WF_FLAGS + 8, key at +0, 0 ends a chain.
   Returns 1 found, 0 absent, -1 unreadable or unterminated. */
static int wf_flag(uint32_t name, uint32_t count, uint64_t entries) {
    uint32_t hash = 1;
    for (uint32_t n = 0; n < count && n < 128; ++n) {
        if (cf_prd(NULL, entries + ((name + n) & (count - 1)) * 12ull, &hash, 4)) return -1;
        if (hash == name) return 1;
        if (!hash) return 0;
    }
    return -1;
}
/* The most advanced story flag decides. Never treat an unreadable chain
   before it as an absent flag. Later flags only fill the log's list. */
static int wf_step(uint32_t *flags) {
    uint32_t count;
    uint64_t entries;
    int step = WF_STEPS;
    *flags = 0;
    if (cf_prd(NULL, g_base + WF_FLAGS, &count, 4) || !count || count > 65536 ||
        (count & (count - 1)) || cf_prd(NULL, g_base + WF_FLAGS + 8, &entries, 8) || !entries) return -1;
    for (int i = 0; i < WF_STEPS; i++) {
        int found = wf_flag(wf_story[i].flag, count, entries);
        if (found < 0 && step == WF_STEPS) return -1;
        if (found < 0) *flags |= WF_FLAGS_PARTIAL;
        if (found > 0) {
            *flags |= 1u << i;
            if (step == WF_STEPS) step = i;
        }
    }
    return step;
}
/* Used slots in the flag set, for the log only. A nearly empty set means the
   save is not loaded yet (the title screen and the first seconds of a load). */
static int wf_flag_use(uint32_t *count) {
    static struct { uint32_t key; uint8_t value[8]; } chunk[256];
    _Static_assert(sizeof chunk[0] == 12, "flag entry");
    uint64_t entries;
    int used = 0;
    if (cf_prd(NULL, g_base + WF_FLAGS, count, 4) || !*count || *count > 65536 ||
        cf_prd(NULL, g_base + WF_FLAGS + 8, &entries, 8) || !entries) return -1;
    for (uint32_t i = 0; i < *count; i += 256) {
        uint32_t n = *count - i < 256 ? *count - i : 256;
        if (cf_prd(NULL, entries + i * 12ull, chunk, n * sizeof chunk[0])) return -1;
        for (uint32_t k = 0; k < n; k++) used += chunk[k].key != 0;
    }
    return used;
}
static const char *wf_season(uint32_t set) {
    static const struct { uint32_t set; const char *name; } names[] = {
        {0x3eac282a, "Winter"}, {0x6a4fdbc9, "Spring"}, {0x91f6d955, "Summer"}, {0x6c51f409, "Autumn"},
    };
    for (unsigned i = 0; i < sizeof names / sizeof *names; i++) if (names[i].set == set) return names[i].name;
    return "unknown";
}

/* Match the set and cycle by name, as the season selector does. Its final
   stores update the two indices and clear the day offset. Only change the
   pair when the offset is already zero, leaving scripted shifts intact. */
struct wf_set { uint32_t name, pad; uint64_t cycles; uint16_t n, cap; uint32_t pad2; };
struct wf_cycle { uint32_t name, start; uint64_t days; uint16_t n, cap; uint8_t rest[20]; };
_Static_assert(sizeof(struct wf_set) == 24 && sizeof(struct wf_cycle) == 40, "season layout");
static int wf_sample_read(struct wf_sample *w) {
    struct wf_set sets[WF_SEASONS];
    uint64_t table;
    uint16_t n, patterns;
    memset(w, 0, sizeof *w);
    if (cf_prd(NULL, g_base + WF_CLOCK, &w->clock, sizeof w->clock) ||
        cf_prd(NULL, g_base + WX_TYPES, &w->types, 4) ||
        cf_prd(NULL, g_base + WF_TARGET, &w->target, 4) ||
        cf_prd(NULL, g_base + WF_HOLD, &w->hold, 4) ||
        cf_prd(NULL, g_base + WF_PINNED, &w->pin, 4) ||
        cf_prd(NULL, g_base + WF_DAYOFS, &w->offset, 4) ||
        cf_prd(NULL, g_base + WF_DAYOFS + 4, &w->fraction, 4) ||
        cf_prd(NULL, g_base + WF_ACTIVE, &w->active, sizeof w->active) ||
        cf_prd(NULL, g_base + WF_SETS - 8, &patterns, 2) || !patterns ||
        cf_prd(NULL, g_base + WF_SETS + 8, &n, 2) || n != WF_SEASONS ||
        cf_prd(NULL, g_base + WF_SETS, &table, 8) || !table ||
        cf_prd(NULL, table, sets, sizeof sets)) return -1;
    w->step = wf_step(&w->flags);
    if (!wf_valid(w)) return -1;
    if (w->pin >= 0 && w->pin == wr_owned()) w->pin = -1;   /* the player's own pin: never a script's leftover */
    int found = 0;
    for (unsigned i = 0; i < n; ++i) {
        struct wf_cycle cycles[8];
        int known = 0;
        for (int k = 0; k < WF_STEPS; k++) known |= wf_story[k].set == sets[i].name;
        for (unsigned k = 0; k < i; ++k) if (sets[k].name == sets[i].name) return -1;
        if (!known || !sets[i].cycles || !sets[i].n || sets[i].n > 8 ||
            (i == w->active.set && w->active.cycle >= sets[i].n) ||
            cf_prd(NULL, sets[i].cycles, cycles, sets[i].n * sizeof *cycles)) return -1;
        if (i == w->active.set) {
            w->set_name = sets[i].name;
            w->cycle_name = cycles[w->active.cycle].name;
        }
        for (unsigned j = 0; j < sets[i].n; ++j) {
            if (!cycles[j].days || !cycles[j].n || cycles[j].n > 4u * patterns) return -1;
            if (w->step < WF_STEPS && sets[i].name == wf_story[w->step].set &&
                cycles[j].name == wf_story[w->step].cycle) {
                w->want = (struct wf_pair){i, j};
                ++found;
            }
        }
    }
    return found == (w->step < WF_STEPS) ? 0 : -1;
}

static void wf_tick(void) {
    /* The Weather row needs the lock rules too: a lock a mission left would keep the player's pick away for good. */
    int gi = cfg_index("Weather fix"), fix = gi >= 0 && g_on[gi];
    if (IS_HERE(gSE) && g_base) se_tick(fix);
    if (!fix && !wr_active()) { if (g_wf.have) wf_reset(); return; }
    const char *who = fix ? "Weather fix" : "Weather row";
    if (!g_base || now_ms() < g_wf_at) return;
    g_wf_at = now_ms() + 3000;
    struct wf_sample w, check;
    if (wf_sample_read(&w)) {
        if (!(g_wf_logged & 2)) lg("%s: waiting for valid clock, story and seasons", who);
        g_wf_logged |= 2;
        wf_init(&g_wf);
        g_wf_event = WF_WAIT;
        return;
    }
    struct wf_sample *prev = &g_wf.prev;
    if (!g_wf.have || w.step != prev->step || w.flags != prev->flags || !wf_same(w.active, prev->active) ||
        w.pin != prev->pin || w.target != prev->target || w.hold != prev->hold || w.offset != prev->offset) {
        char flags[40] = "none";
        size_t at = 0;
        for (int i = WF_STEPS - 1; i >= 0; i--)
            if (w.flags & (1u << i)) at += snprintf(flags + at, sizeof flags - at, "%s%s", at ? " " : "", wf_story[i].tag);
        if (w.flags & WF_FLAGS_PARTIAL) snprintf(flags + at, sizeof flags - at, "%s?", at ? " " : "");
        uint32_t slots = 0;
        int used = wf_flag_use(&slots);
        lg("%s: %02d:%02d season %u/%u (%s %08x), story %s (flags %s, %d of %u slots used), "
           "pin %d target %d hold %d day offset %d%s",
           who, w.clock.hour, w.clock.minute, w.active.set, w.active.cycle, wf_season(w.set_name), w.cycle_name,
           w.step < WF_STEPS ? wf_story[w.step].name : "no matching flag", flags, used, slots,
           w.pin, w.target, w.hold, w.offset, WEATHER_OBSERVE ? " (observe only)" : "");
    }
    se_sample(&w);
    enum wf_action action = wf_decide(&g_wf, &w, wf_latest_save());
    if (action == WF_SEASON && !fix) action = WF_WAIT;
    if (action == WF_SEASON && WF_IN_GAME) { se_again(&w); return; }
    if (action == WF_WAIT) { g_wf_event = WF_WAIT; return; }
    static const char *const why[] = {"wait", "expired hold", "pin after save", "pin after a day", "story season"};
    if (WEATHER_OBSERVE) {
        if (g_wf_event != action) lg("%s: observe only, would correct %s", who, why[action]);
        g_wf_event = action;
        return;
    }
    /* Check story, season and script ownership again after the file scan. */
    if (wf_sample_read(&check) || check.step != w.step || check.pin != w.pin ||
        check.target != w.target || check.hold != w.hold || check.types != w.types ||
        check.offset != w.offset || check.fraction != w.fraction ||
        !wf_same(w.active, check.active) || !wf_same(w.want, check.want) ||
        wf_seconds(&check.clock) < wf_seconds(&w.clock) ||
        wf_seconds(&check.clock) - wf_seconds(&w.clock) > 15) return;
    uint32_t site = action == WF_SEASON ? WF_ACTIVE : action == WF_EXPIRED ? WF_HOLD : WF_PINNED;
    int32_t lock = action == WF_EXPIRED ? 0 : -1;
    const void *value = action == WF_SEASON ? (const void *)&w.want : (const void *)&lock;
    size_t size = action == WF_SEASON ? sizeof w.want : sizeof lock;
    uint64_t back;
    if (cf_pwr(NULL, g_base + site, value, size) || cf_prd(NULL, g_base + site, &back, size) ||
        memcmp(&back, value, size)) {
        lg("%s: failed to confirm %s", who, why[action]);
        g_wf_at = now_ms() + 60000;
        return;
    }
    wf_applied(&g_wf, action);
    lg("%s: %02d:%02d corrected %s", who, w.clock.hour, w.clock.minute, why[action]);
    if (action == WF_SEASON) notify("Weather fix: %s", wf_story[w.step].name);
    else if (action != WF_EXPIRED) notify("%s: released a weather lock a script left behind", who);
}

/* Rain changes only the cloud record pointer. Type names and cloud names
   identify the two donors independently of their indices. */
#define RF_MAXT 512
#define RF_RECS  (WX_TYPES + 0x18)
#define RF_REMAP (WX_TYPES + 0x54)

struct rf_name { uint32_t from, to; };
struct rf_key {
    uint64_t types, clouds, names, dict;
    uint32_t nt, nc, nn, redirects;
    uint16_t count;
    struct rf_name mods[4];
};
struct rf_type {
    uint32_t name, unused[2], modifier;
    uint8_t other[24];
    uint64_t cloud, rest;
};
_Static_assert(sizeof(struct rf_type) == 0x38 && offsetof(struct rf_type, cloud) == 0x28, "weather type");
static struct rf_key g_rf_key;
static int64_t g_rf_at, g_rf_review;
static int g_rf_reported;
static int g_rf_left;           /* types the last plan could not read or write, for the log */
static struct rf_type g_rf_seen[RF_MAXT];
static void rf_reset(void) {
    memset(&g_rf_key, 0, sizeof g_rf_key);
    g_rf_at = g_rf_review = g_rf_reported = g_rf_left = 0;
}
/* The cloud pointers rain_tick changed in this game, with what they held before, so that the LEONIDA row can switch
   Rain Fix off live (rf_undo). Cleared at each game start (game_loop). */
static struct rf_undo { uint64_t at, orig, ours; } g_rf_undo[RF_MAXT];
static unsigned g_rf_nundo;
static void rf_undo_note(uint64_t at, uint64_t orig, uint64_t ours) {
    for (unsigned i = 0; i < g_rf_nundo; i++)
        if (g_rf_undo[i].at == at) { g_rf_undo[i].ours = ours; return; }   /* again after a save load: same original */
    if (g_rf_nundo < RF_MAXT) g_rf_undo[g_rf_nundo++] = (struct rf_undo){at, orig, ours};
}
/* Each cloud pointer that still holds our redirect gets its own value back; one a save load already refilled with
   the game's value is left alone. 0 = nothing failed. rain_tick plans from scratch if the fix goes on again. */
static int rf_undo(void) {
    int back = 0, gone = 0, failed = 0;
    if (!g_rf_nundo) lg("Rain fix: off: nothing to put back from this payload run (any redirects an earlier run made stay "
                        "until the next game start)");
    for (unsigned i = 0; i < g_rf_nundo; i++) {
        uint64_t cur = 0, chk = 0;
        if (cf_prd(NULL, g_rf_undo[i].at, &cur, 8)) { failed++; continue; }
        if (cur != g_rf_undo[i].ours) { gone++; continue; }
        if (cf_pwr(NULL, g_rf_undo[i].at, &g_rf_undo[i].orig, 8) || cf_prd(NULL, g_rf_undo[i].at, &chk, 8) ||
            chk != g_rf_undo[i].orig) { failed++; continue; }
        back++;
    }
    if (g_rf_nundo) lg("Rain fix: off: %d cloud records put back, %d already the game's, %d failed", back, gone, failed);
    g_rf_nundo = 0;
    rf_reset();
    return failed ? -1 : 0;
}

static int rf_tables(struct rf_key *k) {
    memset(k, 0, sizeof *k);
    if (cf_prd(NULL, g_base + WX_TYPES, &k->nt, 4) || !k->nt || k->nt > RF_MAXT ||
        cf_prd(NULL, g_base + WX_TYPES + 4, &k->nc, 4) || !k->nc || k->nc > 64 ||
        cf_prd(NULL, g_base + WX_TYPES + 0x38, &k->types, 8) || !k->types ||
        cf_prd(NULL, g_base + RF_RECS, &k->clouds, 8) || !k->clouds ||
        cf_prd(NULL, g_base + RF_REMAP, &k->nn, 4) || !k->nn || k->nn > 64 ||
        cf_prd(NULL, g_base + RF_REMAP + 4, &k->names, 8) || !k->names ||
        cf_prd(NULL, g_base + CF_DICT_PTR, &k->dict, 8) || !k->dict ||
        cf_prd(NULL, g_base + CF_DICT_N, &k->count, 2) || !k->count ||
        cf_prd(NULL, g_base + RF_MOD_N, &k->redirects, 4) || k->redirects > 4) return -1;
    if (k->redirects && cf_prd(NULL, g_base + RF_MOD_MAP, k->mods, k->redirects * sizeof k->mods[0])) return -1;
    return 0;
}
static int rf_level(const struct rf_key *k, uint32_t h, float *level) {
    struct cf_mem m = {cf_prd, NULL, NULL, g_base};
    struct { uint32_t cap, count; uint64_t list; } head;
    struct cf_prm params[256];
    uint64_t obj;
    uint8_t flags;
    *level = 0;
    if (!h) return 0;
    /* As in the game, substitute the first matching modifier name once. */
    for (unsigned i = 0; i < k->redirects; i++)
        if (k->mods[i].from == h) { h = k->mods[i].to; break; }
    if (!h || cf_mod_ptr(&m, h, &obj) || cf_prd(NULL, obj + 0x48, &flags, 1)) return -1;
    if (flags & 0x80) return 0; /* The game skips disabled modifiers at 0x7BA89B5. */
    if (cf_prd(NULL, obj, &head, sizeof head) ||
        !head.count || !head.list || head.count > 256 ||
        cf_prd(NULL, head.list, params, head.count * sizeof *params)) return -1;
    for (unsigned i = 0; i < head.count; ++i) if (params[i].var == RF_RAIN_VAR) {
        float a = params[i].a;
        if (!(a >= 0 && a <= 1)) return -1;
        *level = a;
        break;
    }
    return 0;
}
static int rf_index(const struct rf_key *k, uint64_t p) {
    uint64_t rel = p - k->clouds;
    return p >= k->clouds && rel < k->nc * 0x170ull && !(rel % 0x170) ? (int)(rel / 0x170) : -1;
}
static int rf_donor(const struct rf_key *k, const struct rf_name *names, const struct rf_type *t,
                    const uint32_t *cloud, uint32_t base, uint32_t expected) {
    uint32_t key = 0;
    int donor = -1;
    for (unsigned i = 0; i < k->nn; ++i) if (names[i].from == base) {
        if (key || !names[i].to) return -1;
        key = names[i].to;
    }
    if (!key) return -1;
    for (unsigned i = 0; i < k->nt; ++i) if (t[i].name == key) {
        int r = rf_index(k, t[i].cloud);
        if (donor >= 0 || r < 0 || cloud[r] != expected) return -1;
        if (base == RF_RAIN_NAME) {
            float level;
            if (rf_level(k, t[i].modifier, &level) || level < 0.8f) return -1;
        }
        donor = r;
    }
    return donor;
}
static void rain_tick(void) {
    int gi = cfg_index("Rain fix");
    if (gi < 0 || !g_on[gi] || !g_base || now_ms() < g_rf_at) return;
    g_rf_at = now_ms() + 5000;
    struct rf_key k, check;
    if (rf_tables(&k)) {
        if (!g_rf_reported) lg("Rain fix: waiting for weather and modifier tables");
        g_rf_reported = 1;
        memset(&g_rf_key, 0, sizeof g_rf_key);
        return;
    }
    if (memcmp(&g_rf_key, &k, sizeof k)) {
        memcpy(&g_rf_key, &k, sizeof k);
        g_rf_reported = 0;
        g_rf_review = 0;
        return; /* Require the same table and dictionary on consecutive polls. */
    }
    static struct rf_type t[RF_MAXT];
    struct rf_name names[64];
    uint32_t cloud[64];
    size_t len = k.nt * sizeof *t;
    if (cf_prd(NULL, k.types, t, len)) return;
    if (now_ms() < g_rf_review && !memcmp(t, g_rf_seen, len)) return;
    if (cf_prd(NULL, k.names, names, k.nn * sizeof *names)) return;
    for (unsigned i = 0; i < k.nc; i++)
        if (cf_prd(NULL, k.clouds + i * 0x170ull, &cloud[i], 4)) return;
    int rr = rf_donor(&k, names, t, cloud, RF_RAIN_NAME, RF_RAIN_CLOUD);
    int ro = rf_donor(&k, names, t, cloud, RF_OVERCAST_NAME, RF_OVERCAST_CLOUD);
    if (rr < 0 || ro < 0 || rr == ro) {
        if (g_rf_reported != 2)
            lg("Rain fix: waiting for verified RAIN and OVERCAST, indices %d/%d, var %u", rr, ro, RF_RAIN_VAR);
        g_rf_reported = 2;
        return;
    }
    int planned = 0, missing = 0, changed = 0, failed = 0;
    static int target[RF_MAXT];
    for (unsigned i = 0; i < k.nt; ++i) {
        target[i] = -1;
        int from = rf_index(&k, t[i].cloud);
        if (from < 0 || !rf_dry(cloud[from]) || !t[i].name) continue;
        float rain;
        if (rf_level(&k, t[i].modifier, &rain)) { missing++; continue; }
        uint32_t want = rf_cloud(cloud[from], rain);
        if (want == cloud[from]) continue;
        target[i] = want == RF_RAIN_CLOUD ? rr : ro;
        if (g_rf_reported != 3)
            lg("Rain fix: type %u (%08x) rain %.2f, cloud %d -> %d", i, t[i].name, (double)rain, from, target[i]);
        planned++;
    }
    if (rf_tables(&check) || memcmp(&check, &k, sizeof k)) { rf_reset(); return; }
    if (!WEATHER_OBSERVE) for (unsigned i = 0; i < k.nt; ++i) {
        if (target[i] < 0) continue;
        struct rf_type cur;
        uint64_t at = k.types + i * sizeof *t;
        uint64_t to = k.clouds + target[i] * 0x170ull, back;
        uint32_t before, after;
        int source = rf_index(&k, t[i].cloud);
        if (source < 0 || cf_prd(NULL, at, &cur, sizeof cur) || cur.name != t[i].name ||
            cur.modifier != t[i].modifier || cur.cloud != t[i].cloud ||
            cf_prd(NULL, cur.cloud, &before, 4) || before != cloud[source] ||
            cf_prd(NULL, to, &after, 4) || after != cloud[target[i]] ||
            cf_pwr(NULL, at + 0x28, &to, 8) || cf_prd(NULL, at + 0x28, &back, 8) || back != to) {
            failed++;
            continue;
        }
        rf_undo_note(at + 0x28, cur.cloud, to);
        t[i].cloud = to;
        changed++;
    }
    if (g_rf_reported != 3 || changed || failed)
        lg("Rain fix: %u types, %u clouds, %u modifiers, %u redirects, RAIN %d OVERCAST %d, %d planned, %d changed, %d unavailable, %d failed%s",
           k.nt, k.nc, k.count, k.redirects, rr, ro, planned, changed, missing, failed,
           WEATHER_OBSERVE ? " (observe only)" : "");
    g_rf_reported = 3;
    g_rf_left = missing + failed;
    memcpy(g_rf_seen, t, len);
    /* A save can refill the same arrays. Also revisit incomplete and empty
       plans, even when the table pointers and counts have not changed. */
    g_rf_review = now_ms() + (g_rf_left ? 15000 : 60000);
}
#endif
