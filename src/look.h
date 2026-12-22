/* What is in the game, read only: the look at everything before the first write (look_all), the CHECK lines while it runs,
   frame rate, criminal profile score and the last line of a game. Included by vipatch.c before patch_game. */
#ifndef LEONIDA_LOOK_H
#define LEONIDA_LOOK_H

/* ---- one patch line in the game */
enum { L_GAME, L_OURS, L_SHARED, L_OTHER, L_UNREAD };   /* the game's bytes, ours, those of another of our options, neither */
static const struct { const char *name; const struct pline *l; int n; } LOOK_MORE[] = {   /* groups without a setting */
    { "120 Hz pacing", ROW_LINES(gHZK) }, { "Color filter", ROW_LINES(gCFS) }, { "Dismemberment", ROW_LINES(gDM) },
    { "Weather and Time of Day", ROW_LINES(gWR) }, { "Season", ROW_LINES(gSE) },
};
#define N_GROUPS (int)(sizeof GROUPS / sizeof GROUPS[0])
#define NMORE (int)(sizeof LOOK_MORE / sizeof LOOK_MORE[0])
static int line_of_ours(const struct pline *l, const uint8_t *cur) {   /* another option's bytes for the same place */
    static uint8_t b[2048];
    for (int i = 0; i < N_GROUPS + NMORE; i++) {
        const struct pline *o = i < N_GROUPS ? GROUPS[i].l : LOOK_MORE[i - N_GROUPS].l;
        int n = i < N_GROUPS ? GROUPS[i].n : LOOK_MORE[i - N_GROUPS].n;
        for (int k = 0; k < n; k++)
            if (o[k].rva == l->rva && o[k].n == l->n && hexb(o[k].new_, b, sizeof b) == (int)l->n && !memcmp(b, cur, l->n)) return 1;
    }
    return 0;
}
static int line_look(uint64_t base, const struct pline *group, const struct pline *l, uint8_t *cur) {
    static uint8_t b[2048];
    if (phys_rw(base + l->rva, cur, l->n, 0)) return L_UNREAD;
    hexb(l->new_, b, sizeof b);
    if (!memcmp(cur, b, l->n)) return L_OURS;
    hexb(l->orig, b, sizeof b);
    if (!memcmp(cur, b, l->n)) return L_GAME;
    if (l->rva == UW_CAVE && uw_cave_state(base) == S_DONE) return L_OURS;             /* its aspect follows the row */
    if (group == gGY && l == gGY) return L_OURS;                                       /* constants, set by gy_tick */
    if (group == gCRG && track_moved_on(l, cur)) return L_OURS;
    if (group == g_names) {
        hexb(l->new_, b, sizeof b);
        if (tab_obj_ours(l, cur, b)) return L_OURS;
#if HAS_RADIO
        int capture, icon;
        if (l->rva == CAP_SITE && !names_site_read(base, &capture, &icon)) return L_OURS;   /* the radio borrows it */
#endif
    }
    return line_of_ours(l, cur) ? L_SHARED : L_OTHER;
}

/* ---- before the first write: every place of every option, on or off. Only for a version we cannot run ourselves.
   Returns 0 = go on, -1 and LOOK_OLDER = write nothing. An option whose place is not as expected is left out one by one later (as always);
   more than LOOK_ODD of them (options that share a place count once) means this is not the game we know, or another mod or an older Leonida is in it. */
#define LOOK_ODD 2
#define LOOK_OLDER (-2)        /* 1.2.0 patched this game */
#define LOOK_WAIT_MS 3000      /* the code is loaded within 200 ms of the start (our logs); the Close game fix has to be in by 6 s */
#define LOOK_FEW_MS 300        /* one or two that stay odd are another mod's: the 120 Hz hook must be in before the game opens its screen (1 to 2 s) */
struct look { int places, game, ours, taken, other, unread, odd; };
static void look_pass(uint64_t base, struct look *k, int say) {
    static uint8_t cur[2048];
    uint32_t seen[64]; int nseen = 0;
    memset(k, 0, sizeof *k);
    for (int i = 0; i < N_GROUPS + NMORE; i++) {
        const struct pline *g = i < N_GROUPS ? GROUPS[i].l : LOOK_MORE[i - N_GROUPS].l;
        int n = i < N_GROUPS ? GROUPS[i].n : LOOK_MORE[i - N_GROUPS].n, odd = 0;
        for (int j = 0; n && IS_HERE(g) && j < n; j++) {
            if (g[j].rva >= OWN_RVA) continue;                 /* not mapped yet */
            int s = line_look(base, g, &g[j], cur);
            k->places++;
            k->game += s == L_GAME; k->ours += s == L_OURS || s == L_SHARED;
            if (s != L_OTHER && s != L_UNREAD) continue;
            int cave = line_is_cave(&g[j]);                    /* a free place another mod uses says nothing about the game */
            if (s == L_UNREAD) k->unread++; else if (cave) k->taken++; else k->other++;
            if (s == L_UNREAD || !cave) {
                int x = 0;
                while (x < nseen && seen[x] != g[j].rva) x++;
                if (x == nseen) odd = 1;
                if (x == nseen && nseen < 64) seen[nseen++] = g[j].rva;
            }
            if (say) lg("LOOK %s: rva %x %s (%u bytes, it starts with %02x%02x%02x%02x)", i < N_GROUPS ? GROUPS[i].name : LOOK_MORE[i - N_GROUPS].name,
                        g[j].rva, s == L_UNREAD ? "not readable" : cave ? "is not free" : "is not the game's code", g[j].n,
                        s == L_UNREAD ? 0 : cur[0], s == L_UNREAD || g[j].n < 2 ? 0 : cur[1], s == L_UNREAD || g[j].n < 3 ? 0 : cur[2],
                        s == L_UNREAD || g[j].n < 4 ? 0 : cur[3]);
        }
        k->odd += odd;
    }
}
static int look_all(pid_t pid, uint64_t base) {
    struct look k;
    int64_t t0 = now_ms(), few = -1;
#ifdef OLDER_SITE
    static const uint8_t older[8] = { JMP5(OLDER_SITE, OLDER_NAMES), 0x90, 0x90, 0x90 };
    uint8_t site[8];
    if (!phys_rw(base + OLDER_SITE, site, 8, 0) && !memcmp(site, older, 8)) {
        lg("LOOK: Leonida 1.2.0's jump is at rva %x: NOTHING is written", OLDER_SITE);
        return LOOK_OLDER;
    }
#endif
    for (;;) {                                                 /* the code may still be loading */
        if (proc_cr3(pid) != g_cr3) return -1;
        look_pass(base, &k, 0);
        if (!k.odd || now_ms() - t0 >= LOOK_WAIT_MS) break;
        if (k.odd > LOOK_ODD) few = -1;
        else if (few < 0) few = now_ms();
        else if (now_ms() - few >= LOOK_FEW_MS) break;
        usleep(20000);
    }
    if (k.odd || k.taken) look_pass(base, &k, 1);
    int stop = k.odd > LOOK_ODD || !(k.game + k.ours);
    lg("LOOK: %d places before the first write (%lld ms): %d the game's, %d ours, %d taken by another mod, %d other code, %d not "
       "readable; %d option(s) do not fit%s", k.places, (long long)(now_ms() - t0), k.game, k.ours, k.taken, k.other, k.unread, k.odd,
       stop ? ": NOTHING is written" : "");
    return stop ? -1 : 0;
}

/* ---- values without original bytes, once the player is in the game: what they hold and whether that makes sense */
struct look_data { const char *name; uint32_t rva; int size; uint32_t lo, hi; };   /* size 8 = a pointer */
static const struct look_data LOOK_DATA[] = {
    { "frame time in us", FRAME_US, 4, 5000, 100000 }, { "frame lock", FRAMELOCK, 1, 0, 255 }, { "frame counter", FRAME_COUNT, 4, 1, ~0u },
    { "player", PLAYER_PED, 8, 0, 0 }, { "entity pool stride", ENTITY_POOL, 4, 1, 0x100000 }, { "radio", RADIO_OBJECT, 8, 0, 0 },
    { "game settings", GAME_SETTINGS, 8, 0, 0 }, { "picture modifiers", CF_MODS_N, 2, 1, 0xFFFF }, { "criminal profiles", PROFILES, 8, 0, 0 },
#if HAS_WORLD
    { "weather types", WX_TYPES, 4, 1, 512 }, { "season table", WF_SETS, 8, 0, 0 }, { "seasons", WF_SETS + 8, 2, 4, 4 },
#endif
};
static void look_values(void) {
    int bad = 0;
    if (proc_cr3(g_pid) != g_cr3) return;
    for (size_t i = 0; i < sizeof LOOK_DATA / sizeof LOOK_DATA[0]; i++) {
        const struct look_data *d = &LOOK_DATA[i];
        uint64_t v = 0;
        int r = phys_rw(g_base + d->rva, &v, (size_t)d->size, 0);
        int ok = !r && (d->size == 8 ? v > 0xFFFF && v < 1ull << 47 : v >= d->lo && v <= d->hi);
        bad += !ok;
        if (r) lg("LOOK %s: rva %x not readable", d->name, d->rva);
        else lg("LOOK %s: rva %x holds %llx%s", d->name, d->rva, (unsigned long long)v, ok ? "" : ", NOT as expected");
    }
    lg("LOOK: %d value(s) not as expected", bad);
}

/* ---- the frame rate, from the game's own frame counter (it stands still in the pause menu) */
static struct { uint32_t last, least; int64_t at; long frames, ms; int still, have; } g_fps;
static void fps_tick(void) {
    uint32_t f = 0;
    if (phys_rw(g_base + FRAME_COUNT, &f, 4, 0)) return;
    int64_t t = now_ms();
    if (g_fps.have) {
        uint32_t d = f - g_fps.last, ms = (uint32_t)(t - g_fps.at);
        if (!d || d > 1000 || !ms) g_fps.still++;              /* paused, loading, or the counter started again */
        else {
            uint32_t tenths = d * 10000 / ms;
            g_fps.frames += d; g_fps.ms += ms;
            if (!g_fps.least || tenths < g_fps.least) g_fps.least = tenths;
        }
    }
    g_fps.last = f; g_fps.at = t; g_fps.have = 1;
    if (g_fps.ms + g_fps.still * 1000 < 60000) return;
    uint8_t lock = 0; uint32_t us = 0;
    phys_rw(g_base + FRAMELOCK, &lock, 1, 0);
    phys_rw(g_base + FRAME_US, &us, 4, 0);
    long avg = g_fps.ms ? g_fps.frames * 10000 / g_fps.ms : 0;
    lg("FPS: %ld.%ld in the last minute, slowest second %u.%u, %d s without a new picture (frame lock 0x%02x, frame time %u us)",
       avg / 10, avg % 10, g_fps.least / 10, g_fps.least % 10, g_fps.still, lock, us);
    g_fps.frames = g_fps.ms = 0; g_fps.still = 0; g_fps.least = 0;
}

/* ---- the criminal profile score, which the game never shows. The table as the game's own lookup reads it
   (PROFILE_LOOKUP in the notes): groups of 16, each 16 control bytes (0x80 and up = empty) and 16 slots of 0x170 bytes. */
#define PROFILE_GROUP 0x1710u
static float g_score[2];
static int g_score_known[2];
static int score_read(uint32_t who, float *score) {            /* 1 = found */
    static uint8_t g[PROFILE_GROUP];
    uint64_t m = 0, data = 0; uint32_t n = 0;
    if (phys_rw(g_base + PROFILES, &m, 8, 0) || !m || phys_rw(m + 0x148, &n, 4, 0) || !n || n > 64 || phys_rw(m + 0x150, &data, 8, 0) || !data) return 0;
    for (uint32_t i = 0; i < n; i++) {
        if (phys_rw(data + i * (uint64_t)PROFILE_GROUP, g, sizeof g, 0)) return 0;
        for (int k = 0; k < 16; k++) {
            const uint8_t *slot = g + 0x10 + k * 0x170;
            if (g[k] >= 0x80 || memcmp(slot, &who, 4)) continue;
            memcpy(score, slot + 8 + 0x144, 4);
            return *score >= -1e6f && *score <= 1e6f;
        }
    }
    return 0;
}
static void score_tick(void) {
    static const struct { const char *name; uint32_t id; } WHO[2] = { { "Jason", 0x257E5BACu }, { "Lucia", 0x2FE5AF54u } };
    for (int i = 0; i < 2; i++) {
        float s = 0;
        if (!score_read(WHO[i].id, &s) || (g_score_known[i] && s == g_score[i])) continue;
        if (g_score_known[i]) lg("Criminal profile: %s %.1f, was %.1f", WHO[i].name, (double)s, (double)g_score[i]);
        else lg("Criminal profile: %s %.1f", WHO[i].name, (double)s);
        g_score[i] = s; g_score_known[i] = 1;
    }
}

/* ---- CHECK: one line per option that is on, one for all that are off */
static int off_line_stays(const struct pline *g, int k) {      /* a site of ours that stays in although its option is off */
    for (int i = 0; i < N_GROUPS; i++)                         /* an option that is on has the same line (60 and 40 FPS) */
        for (int j = 0; g_on[i] && j < GROUPS[i].n; j++) if (GROUPS[i].l[j].rva == g[k].rva) return 1;
    if (g == gW21 || g == gW32) return k == 2;                 /* the aspect site, on a cave at 16:9 */
    if (g != gL || k < LENS_LINES) return 0;                   /* the lines No Bloom shares */
    int nb = cfg_index("No Bloom");
    return nb >= 0 && g_on[nb];
}
static const char *left_out_why(const struct pline *g) {       /* on in settings.txt, but not in this game on purpose */
    if (g == gHZ && g_hz_off) return g_hz_off;
    if (g == g40 && (g_40_wait || g_hz_off)) return "120 Hz is not on";
    if (g == gV) {
        int a = cfg_index("Ultrawide 21:9"), b = cfg_index("Ultrawide 32:9");
        if ((a >= 0 && g_on[a]) || (b >= 0 && g_on[b])) return "Ultrawide is on";
    }
    return NULL;
}
static void check_group(int i, int *off, int *off_bad) {
    static uint8_t cur[2048];
    const struct pgroup *g = &GROUPS[i];
    int ours = 0, game = 0, other = 0;
    uint32_t at = 0;
    for (int k = 0; k < g->n; k++) {
        int s = line_look(g_base, g->l, &g->l[k], cur);
        if (!g_on[i] && (s == L_OURS || s == L_SHARED) && (line_is_cave(&g->l[k]) || s == L_SHARED || off_line_stays(g->l, k))) s = L_GAME;
        if (!g_own && g->l[k].rva >= OWN_RVA && !g_on[i]) s = L_GAME;     /* no block, nothing in it */
        ours += s == L_OURS; game += s == L_GAME; other += s != L_OURS && s != L_GAME;
        if (!at && s != (g_on[i] ? L_OURS : L_GAME)) at = g->l[k].rva;
    }
    const char *why = g_on[i] ? left_out_why(g->l) : NULL;
    if (why) { lg("CHECK %s: wanted on, left out (%s)", g->name, why); return; }
    if (g_on[i]) {
        lg("CHECK %s: wanted on, %d/%d ours%s", g->name, ours, g->n, ours == g->n ? ", ok" : "");
        if (ours != g->n) lg("CHECK %s: WRONG, %d the game's, %d neither, first at rva %x", g->name, game, other, at);
        return;
    }
    ++*off;
    if (game == g->n) return;
    ++*off_bad;
    lg("CHECK %s: wanted off, WRONG: %d of %d still ours, %d neither, first at rva %x", g->name, ours, g->n, other, at);
}
static void check_all(void) {
    int off = 0, off_bad = 0;
    lg("CHECK: %ld s in the game", g_play_s);
    for (int i = 0; i < N_GROUPS; i++) {
        if (!supported_setting(&GROUPS[i])) continue;
        if (proc_cr3(g_pid) != g_cr3) return;          /* it closed meanwhile: never walk its freed page tables */
        if (GROUPS[i].n) { check_group(i, &off, &off_bad); continue; }
        if (!g_on[i]) off++;
        else {
            struct check_note *c = check_note(GROUPS[i].name);
            if (!c || (!c->text[0] && !c->counts)) lg("CHECK %s: wanted on, nothing reported yet", GROUPS[i].name);
        }
    }
    lg("CHECK: %d option(s) off, %d of them WRONG", off, off_bad);
    for (size_t i = 0; i < sizeof g_notes / sizeof g_notes[0] && g_notes[i].name; i++) {
        struct check_note *c = &g_notes[i];
        int gi = cfg_index(c->name);
        if (gi >= 0 && !g_on[gi]) continue;
        if (c->text[0]) lg("CHECK %s: %s, %s", c->name, c->text, c->ok ? "ok" : "WRONG");
        if (c->counts) lg("CHECK %s: its code ran %u times, %u since the last CHECK", c->name, c->ran, c->ran - c->ran_then);
        c->ran_then = c->ran;
    }
}

/* ---- per game */
#define CHECK_FIRST_MS 60000
#define CHECK_EVERY_MS 300000
static int64_t g_score_at;
static int g_values_said;
static void look_new_game(void) {
    memset(g_notes, 0, sizeof g_notes); memset(&g_fps, 0, sizeof g_fps); memset(g_score_known, 0, sizeof g_score_known);
    g_check_at = g_score_at = g_row_at = 0; g_play_s = 0; g_values_said = 0; g_row_last[0] = 0;
}
static void look_tick(void) {                                  /* once a second, only while a player exists */
    uint64_t ped = 0;
    if (phys_rw(g_base + PLAYER_PED, &ped, 8, 0) || !ped) { g_fps.have = 0; return; }
    int64_t t = now_ms();
    if (!g_play_s++) { lg("In the game %lld s after GTA VI started", (long long)(gta_age_ms() / 1000)); g_check_at = t + CHECK_FIRST_MS; }
    if (g_play_s >= 10 && !g_values_said) { g_values_said = 1; look_values(); }
    fps_tick();
    if (t >= g_score_at) { g_score_at = t + 5000; score_tick(); }
    if (t >= g_check_at) { g_check_at = t + CHECK_EVERY_MS; check_all(); }
}
static void look_end(void) {                                   /* which of the two it was, a crash or a close, the payload cannot see */
    if (g_row_last[0]) lg("GTA VI is gone, after %ld s in the game. Last row changed: %s, %lld s before", g_play_s, g_row_last, (long long)((now_ms() - g_row_at) / 1000));
    else lg("GTA VI is gone, after %ld s in the game. No row was changed", g_play_s);
}

/* ---- at the top of every game: the build and what is on */
static void look_settings(const int *on, const char *what, int want) {
    char b[220]; size_t n = 0; int count = 0;
    for (int i = 0; i < N_GROUPS; i++) {
        if (on[i] != want) continue;
        const char *name = GROUPS[i].name;
        if (n && n + strlen(name) + 3 > sizeof b) { lg("%s: %s", what, b); n = 0; }
        n += (size_t)snprintf(b + n, sizeof b - n, "%s%s", n ? ", " : "", name);
        count++;
    }
    lg("%s: %s", what, count ? b : "none");
}
static void look_top(void) {
    lg("---- %s, its half for GTA VI " GAME_VERSION, g_build);
    look_settings(g_on, "settings.txt on", 1);
    look_settings(g_on, "settings.txt off", 0);
}
#endif
