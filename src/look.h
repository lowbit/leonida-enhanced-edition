/* What is in the game, read only: the look at everything before the first write (look_all), the CHECK lines while it runs,
   frame rate, criminal profile score and the last line of a game. Included by vipatch.c before patch_game. */
#ifndef LEONIDA_LOOK_H
#define LEONIDA_LOOK_H

/* ---- one patch line in the game */
enum { L_GAME, L_OURS, L_SHARED, L_OTHER, L_UNREAD };   /* the game's bytes, ours, those of another of our options, neither */
static const struct { const char *name; const struct pline *l; int n; } LOOK_MORE[] = {   /* groups without a setting */
    { "120 Hz pacing", ROW_LINES(gHZK) }, { "Color filter", ROW_LINES(gCFS) }, { "Dismemberment", ROW_LINES(gDM) }, { "Camera Distance", ROW_LINES(gCD) },
    { "Weather and Time of Day", ROW_LINES(gWR) }, { "Season", ROW_LINES(gSE) }, { "Looks' own hair", ROW_LINES(gLH) }, { "No clothing in Photo Studio", ROW_LINES(gNP) },
};
#define NMORE (int)(sizeof LOOK_MORE / sizeof LOOK_MORE[0])
static int line_of_ours(uint64_t base, const struct pline *l, const uint8_t *cur) {   /* another option's bytes for the same place */
    static uint8_t b[2048];
    for (int i = 0; i < N_GROUPS + NMORE; i++) {
        const struct pline *o = i < N_GROUPS ? GROUPS[i].l : LOOK_MORE[i - N_GROUPS].l;
        int n = i < N_GROUPS ? GROUPS[i].n : LOOK_MORE[i - N_GROUPS].n;
        for (int k = 0; k < n; k++)
            if (o[k].rva == l->rva && o[k].n == l->n && line_new(base, &o[k], b, sizeof b) == (int)l->n && !memcmp(b, cur, l->n)) return 1;
    }
    return 0;
}
static int line_look(uint64_t base, const struct pline *group, const struct pline *l, uint8_t *cur) {
    static uint8_t b[2048];
    if (phys_rw(base + l->rva, cur, l->n, 0)) return L_UNREAD;
    line_new(base, l, b, sizeof b);
    if (!memcmp(cur, b, l->n)) return L_OURS;
    hexb(l->orig, b, sizeof b);
    if (!memcmp(cur, b, l->n)) return L_GAME;
    if (l->rva == UW_CAVE && uw_cave_state(base) == S_DONE) return L_OURS;             /* its aspect follows the row */
    if (group == gGY && l == gGY) return L_OURS;                                       /* constants, set by gy_tick */
    if (group == gCRG && track_moved_on(l, cur)) return L_OURS;
    if (group == g_names) {
        line_new(base, l, b, sizeof b);
        if (tab_obj_ours(base, l, cur, b)) return L_OURS;
#if HAS_RADIO
        int capture;
        if (l->rva == CAP_SITE && !names_site_read(base, &capture)) return L_OURS;   /* the radio borrows it */
#endif
    }
    return line_of_ours(base, l, cur) ? L_SHARED : L_OTHER;
}

/* ---- before the first write: every place of every option, on or off. Only for a version we cannot run ourselves.
   Returns 0 = go on, -1 and LOOK_OLDER = write nothing. An option whose place is not as expected is left out one by one later (as always);
   more than LOOK_ODD of them (options that share a place count once) means this is not the game we know, or an older Leonida is in it.
   The three windows of build.h have proved the version before, so a mod that sets frame rate, resolution, FOV, motion blur and dark edges
   (ViceTuner does) is no reason to leave the rest out. */
#define LOOK_ODD 6
#define LOOK_OLDER (-2)        /* 1.2.0 patched this game */
#define LOOK_WAIT_MS 3000      /* the code is loaded within 200 ms of the start (our logs); the Close game fix has to be in by 6 s */
#define LOOK_FEW_MS 300        /* a few that stay odd are another mod's: the 120 Hz hook must be in before the game opens its screen (1 to 2 s) */
struct look { int places, game, ours, taken, other, unread, odd; };
static void look_pass(uint64_t base, struct look *k, int say) {
    static uint8_t cur[2048];
    uint32_t seen[64]; int nseen = 0;
    memset(k, 0, sizeof *k);
    for (int i = 0; i < N_GROUPS + NMORE; i++) {
        const struct pline *g = i < N_GROUPS ? GROUPS[i].l : LOOK_MORE[i - N_GROUPS].l;
        int n = i < N_GROUPS ? GROUPS[i].n : LOOK_MORE[i - N_GROUPS].n, odd = 0;
        if (g == gUC && !uc_wanted()) continue;                /* off or another title: its place is no reason to leave the others out */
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
static int look_all(pid_t pid, uint64_t base, int held) {      /* held = the game is stopped, and runs on in the waits only */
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
        if (held) kill(pid, SIGCONT);
        usleep(held && k.odd <= LOOK_ODD ? 5000 : 20000);      /* code still missing: it only comes while the game runs */
        if (held) kill(pid, SIGSTOP);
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
    { "region word", REGION_WORD, 4, 1, ~0u }, { "game settings", GAME_SETTINGS, 8, 0, 0 }, { "picture modifiers", CF_MODS_N, 2, 1, 0xFFFF }, { "criminal profiles", PROFILES, 8, 0, 0 }, { "PS5 Pro", PRO_CONSOLE, 1, 0, 1 },
    { "relationship", RL_MGR, 8, 0, 0 }, { "map icons", MK_POOL, 8, 0, 0 }, { "button prompts", SI_PROMPTS, 8, 0, 0 },
#if HAS_WORLD
    { "weather types", WX_TYPES, 4, 1, 512 }, { "season table", WF_SETS, 8, 0, 0 }, { "seasons", WF_SETS + 8, 2, 4, 4 },
    { "scripts' save list", GYM_SAVES + 8, 8, 0, 0 }, { "script objects", GYM_POOLS, 8, 0, 0 }, { "piece lists", FACE_LISTS, 8, 0, 0 },
    { "cars on a route", RACE_TABLE, 4, 0, 64 }, { "script threads", RACE_THREADS, 8, 0, 0 },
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

/* ---- does the game run at the right speed? Its own clock (ms, the word before its frame counter) against real time, over the seconds with
   pictures: one line after 60 of them, one more after the next 240. A second that makes no sense (a save was loaded) or in slow motion does not count. */
static struct { uint32_t last; long game, real; int said; } g_speed;
static void speed_second(uint32_t clock, uint32_t ms) {
    uint32_t game = clock - g_speed.last;
    int counts = game >= ms / 2 && game <= ms * 3;
    if (speed_seen(counts ? game : 0, ms)) { g_speed.game = g_speed.real = 0; return; }   /* put right from here on: the line below is about that */
    if (!counts) return;
    g_speed.game += game; g_speed.real += ms;
    if (g_speed.said > 1 || g_speed.real < (g_speed.said ? 240000 : 60000)) return;
    long part = (g_speed.game * 100 + g_speed.real / 2) / g_speed.real;
    int i = rate_chosen();
    lg("Game speed: %ld.%02ld of real time over %ld s of play, %s (Frame Rate: %s, 120 Hz %s)", part / 100, part % 100, g_speed.real / 1000,
       part > 110 ? "TOO FAST" : part < 90 ? "slower (slow motion in the game does that too)" : "right", i < 0 ? "30 FPS" : GROUPS[i].name, hz_on() ? "on" : "off");
    g_speed.said++; g_speed.game = g_speed.real = 0;
}

/* ---- the frame rate, from the game's own frame counter (it stands still in the pause menu) */
static struct { uint32_t last, least; int64_t at; long frames, ms; int still, have; } g_fps;
static void fps_tick(void) {
    uint32_t now[2] = { 0, 0 }, f;                             /* the clock and the counter in one read */
    if (phys_rw(g_base + FRAME_COUNT - 4, now, 8, 0)) return;
    f = now[1];
    int64_t t = now_ms();
    if (g_fps.have) {
        uint32_t d = f - g_fps.last, ms = (uint32_t)(t - g_fps.at);
        if (!d || d > 1000 || !ms) { g_fps.still++; speed_seen(0, 1); rate_second(0, 1); }   /* paused, loading, or the counter started again */
        else {
            uint32_t tenths = d * 10000 / ms;
            g_fps.frames += d; g_fps.ms += ms;
            if (!g_fps.least || tenths < g_fps.least) g_fps.least = tenths;
            speed_second(now[0], ms);
            rate_second(d, ms);
        }
    }
    g_speed.last = now[0];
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
static int is_on(const char *name) { int i = cfg_index(name); return i >= 0 && g_on[i]; }
static int ck_wanted(int i) {          /* Menu Music on Radio puts the lines of Off in too */
    return g_on[i] || (GROUPS[i].l == gMM && is_on("Menu music radio"));
}
static uint8_t g_was_on[N_GROUPS];     /* on at some time in this game: this payload run put it in */
static int g_uw_start;                 /* Ultrawide was on when the game was patched, so the FOV lines were left out */
static void look_on(void) { for (int i = 0; i < N_GROUPS; i++) g_was_on[i] |= ck_wanted(i) != 0; }
/* Two choices of one row, both on in settings.txt: the first one goes in, and this one stays out for it. The tab never writes both. */
static const char *other_choice(const struct pline *l) {
    if (l == g40 && is_on("60 FPS")) return "60 FPS is on";
    if (l == g720 && is_on("1080p")) return "1080p is on";
    if (l == gPT && is_on("PS5 preset on PS5 Pro with PSSR")) return "the preset with PSSR is on";
    if (l == gW32 && is_on("Ultrawide 21:9")) return "Ultrawide 21:9 is on";
    return NULL;
}
/* On in settings.txt, but not in this game on purpose, or not yet. */
static const char *left_out_why(const struct pgroup *g, int whole, int in_block) {
    const struct pline *l = g->l;
    int uw = is_on("Ultrawide 21:9") || is_on("Ultrawide 32:9");
    if (l == gHZ && g_hz_off) return g_hz_off;
    if (l == gUC && g_uc_off) return g_uc_off;
    if (l == g40 && (g_40_wait || g_hz_off)) return g_hz_off ? g_hz_off : "120 Hz is not on";
    if (l == gV && uw) return "Ultrawide is on";
    if (whole) return NULL;
    const char *other = other_choice(l);
    if (other) return other;
    if (l == gV && g_uw_start) return "Ultrawide was on when the game started: FOV follows at the next start";
    if (in_block && g_own_pending) return "its memory block is not made yet";
    const struct check_note *c = check_find(g->name, 0);
    return c ? c->left : NULL;
}
static int all_ours(const struct pline *l, int n) {
    static uint8_t cur[2048];
    for (int k = 0; k < n; k++) if (line_look(g_base, l, &l[k], cur) != L_OURS) return 0;
    return 1;
}
/* A CHECK reads about 300 places and writes up to 50 lines, 70 to 150 ms on the console. So it runs in slices in game_loop's
   50 ms rounds. When an option changes in between, the one being read is read again from its first line. */
#define CHECK_SLICE 10                 /* ms per round */
static struct {
    int part;                          /* 0 = none is running, 1 = the options' code, 2 = the notes */
    int i, k;                          /* the option (or note) and its line */
    int ours, game, other, in_block; uint32_t at;
    int off, off_bad, rounds; int64_t longest;
    int on[N_GROUPS], waits;           /* the settings when the option's first line was read */
} g_ck;
static int ck_waits(void) { return g_own_pending * 2 + g_40_wait; }
static void ck_option(int i) {
    g_ck.i = i; g_ck.k = g_ck.ours = g_ck.game = g_ck.other = g_ck.in_block = 0; g_ck.at = 0;
    memcpy(g_ck.on, g_on, sizeof g_ck.on); g_ck.waits = ck_waits();
}
static void ck_line(void) {
    static uint8_t cur[2048], b[2048];
    const struct pgroup *g = &GROUPS[g_ck.i];
    const struct pline *l = &g->l[g_ck.k];
    int on = ck_wanted(g_ck.i), s = line_look(g_base, g->l, l, cur);
    if (!on && (s == L_OURS || s == L_SHARED) && (line_is_cave(l) || s == L_SHARED || off_line_stays(g->l, g_ck.k))) s = L_GAME;
    if (!g_own && l->rva >= OWN_RVA && !on) s = L_GAME;        /* no block, nothing in it */
    if (on && s == L_OURS && l->rva == UW_CAVE && (line_new(g_base, l, b, sizeof b), memcmp(cur, b, l->n))) s = L_OTHER;   /* another aspect */
    g_ck.in_block |= l->rva >= OWN_RVA;
    g_ck.ours += s == L_OURS; g_ck.game += s == L_GAME; g_ck.other += s != L_OURS && s != L_GAME;
    if (!g_ck.at && s != (on ? L_OURS : L_GAME)) g_ck.at = l->rva;
    g_ck.k++;
}
/* settings.txt wants something else than this game has: a row that acts from the next start, or an edited file */
static const char *ck_next(int i) {
    int radio = cfg_index("Custom radio");
    if (g_only_tab || g_cfg[i] == g_on[i]) return "";                        /* a safe start: its own line says it for all */
    if (GROUPS[i].l == g_names && radio >= 0 && g_cfg[radio]) return "";     /* Custom radio keeps the tab */
    return g_cfg[i] ? "; on from the next game start" : "; off from the next game start";
}
static void ck_say(void) {             /* all lines of an option are read */
    const int i = g_ck.i, ours = g_ck.ours, game = g_ck.game, other = g_ck.other;
    const struct pgroup *g = &GROUPS[i];
    const char *why = ck_wanted(i) ? left_out_why(g, ours == g->n, g_ck.in_block) : NULL;
    if (why) { lg("CHECK %s: wanted on, left out (%s)%s", g->name, why, ck_next(i)); return; }
    /* the lines of Menu Music Off for its Radio: all the game's is right only while the radio's own code is not in */
    if (ck_wanted(i) && (g_on[i] || game != g->n || all_ours(ROW_LINES(gMR)))) {
        const char *by = g_on[i] ? "wanted on" : "in for Menu music radio";
        if (ours != g->n && g->l == g3 && all_ours(ROW_LINES(g3_xml))) {   /* No Vignette the way a patch tool's XML does it */
            lg("CHECK %s: wanted on, in as another tool's patch, ok", g->name);
            return;
        }
        lg("CHECK %s: %s, %d/%d ours%s%s", g->name, by, ours, g->n, ours == g->n ? ", ok" : "", ck_next(i));
        if (ours != g->n) lg("CHECK %s: WRONG, %d the game's, %d neither, first at rva %x%s", g->name, game, other, g_ck.at,
                             g_ck.in_block && !g_own ? " (its memory block could not be made)" : "");
        return;
    }
    g_ck.off++;
    if (g_guard_told[i]) { lg("CHECK %s: off, another mod wrote over its code", g->name); return; }
    if (game == g->n) {
        if (*ck_next(i)) lg("CHECK %s: off in this game%s", g->name, ck_next(i));
        return;
    }
    if (!ours) lg("CHECK %s: wanted off, and %d of %d places hold neither the game's code nor ours, first at rva %x", g->name, other, g->n, g_ck.at);
    else if (!g_was_on[i]) lg("CHECK %s: wanted off, %d of %d still in from before this start of Leonida or from another patch tool, until "
                              "the next start of the game", g->name, ours, g->n);
    else {
        g_ck.off_bad++;
        lg("CHECK %s: wanted off, WRONG: %d of %d still ours, %d neither, first at rva %x", g->name, ours, g->n, other, g_ck.at);
    }
}
static void ck_note(struct check_note *c) {
    static const char *const VERDICT[] = { ", WRONG", ", ok", "" };
    int gi = cfg_index(c->name);
    if (gi >= 0 && !g_on[gi]) return;
    if (c->text[0]) lg("CHECK %s: %s%s", c->name, c->text, VERDICT[c->ok]);
    if (c->counts) lg("CHECK %s: its code ran %u times, %u since the last CHECK", c->name, c->ran, c->ran - c->ran_then);
    c->ran_then = c->ran;
}
static void check_start(void) {
    look_on();
    memset(&g_ck, 0, sizeof g_ck);
    g_ck.part = 1; ck_option(0);
    lg("CHECK: %ld s in the game", g_play_s);
}
static int check_next(void) {          /* one place or one line of the log; 0 = nothing left */
    if (g_ck.part == 2) {
        if (g_ck.i == (int)(sizeof g_notes / sizeof g_notes[0]) || !g_notes[g_ck.i].name) return 0;
        ck_note(&g_notes[g_ck.i++]);
        return 1;
    }
    if (g_ck.i == N_GROUPS) {
        lg("CHECK: %d option(s) off, %d of them WRONG", g_ck.off, g_ck.off_bad);
        g_ck.part = 2; g_ck.i = 0;
        return 1;
    }
    const struct pgroup *g = &GROUPS[g_ck.i];
    if (supported_setting(g)) {
        if (g_ck.k < g->n) { ck_line(); return 1; }
        if (g->n) ck_say();
        else if (!g_on[g_ck.i]) g_ck.off++;
        else {
            const struct check_note *c = check_find(g->name, 0);
            if (!c || (!c->text[0] && !c->counts)) lg("CHECK %s: wanted on, nothing reported yet", g->name);
        }
    }
    ck_option(g_ck.i + 1);
    return 1;
}
static void check_step(void) {
    if (!g_ck.part) return;
    int64_t t0 = now_ms(), t = t0;
    int more = 1, looked = -1;
    if (g_ck.part == 1 && (memcmp(g_ck.on, g_on, sizeof g_ck.on) || g_ck.waits != ck_waits())) ck_option(g_ck.i);
    while (more && t - t0 < CHECK_SLICE) {
        if (g_ck.part == 1 && g_ck.i != looked) {      /* it closed meanwhile: never walk its freed page tables */
            if (proc_cr3(g_pid) != g_cr3) { g_ck.part = 0; return; }
            looked = g_ck.i;
        }
        more = check_next();
        t = now_ms();
    }
    g_ck.rounds++;
    if (t - t0 > g_ck.longest) g_ck.longest = t - t0;
    if (more) return;
    g_ck.part = 0;
    lg("CHECK end: %d round(s), the longest %lld ms", g_ck.rounds, (long long)g_ck.longest);
}

/* ---- per game */
#define CHECK_EVERY_MS 300000
static int64_t g_score_at;
static int g_values_said;
static void look_new_game(void) {
    memset(g_notes, 0, sizeof g_notes); memset(&g_fps, 0, sizeof g_fps); memset(&g_speed, 0, sizeof g_speed); memset(g_score_known, 0, sizeof g_score_known);
    g_check_at = g_score_at = g_row_at = 0; g_play_s = 0; g_values_said = 0; g_row_last[0] = 0;
    memset(g_was_on, 0, sizeof g_was_on); g_ck.part = 0;
    look_on();
    g_uw_start = is_on("Ultrawide 21:9") || is_on("Ultrawide 32:9");
}
static void look_tick(void) {                                  /* once a second, only while a player exists */
    uint64_t ped = 0;
    look_on();
    if (phys_rw(g_base + PLAYER_PED, &ped, 8, 0) || !ped) { g_fps.have = 0; speed_seen(0, 1); return; }
    int64_t t = now_ms();
    if (!g_play_s++) { lg("In the game %lld s after GTA VI started", (long long)(gta_age_ms() / 1000)); g_check_at = t + CHECK_FIRST_MS; }
    if (g_play_s >= 10 && !g_values_said) { g_values_said = 1; look_values(); }
    fps_tick();
    if (t >= g_score_at) { g_score_at = t + 5000; score_tick(); }
    if (t >= g_check_at && !g_ck.part) { g_check_at = t + CHECK_EVERY_MS; check_start(); }
    check_step();                                               /* and in the 50 ms rounds */
}
static void look_end(void) {                                   /* how it ended comes after this (game_end.h) */
    if (g_row_last[0]) lg("GTA VI is gone, after %ld s in the game. Last row changed: %s, %lld s before", g_play_s, g_row_last, (long long)((now_ms() - g_row_at) / 1000));
    else lg("GTA VI is gone, after %ld s in the game. No row was changed", g_play_s);
}

/* ---- at the top of every game: the build and what is on */
static void look_settings(const int *on, const char *what, int want) {
    char b[220]; size_t n = 0; int count = 0;
    for (int i = 0; i < N_GROUPS; i++) {
        if (!!on[i] != want) continue;                         /* the camera's distances are percentages */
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
