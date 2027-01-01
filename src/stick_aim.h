/* The rows of the section Aim: the payload's side of asm/stick_aim.asm. Its code goes in with Gyro Aim's (gGY), which it
   runs behind: the group is in the game while one of the two options is on, and gy_tick gives the gyro part mode 0 while only the stick is wanted.
   On or off is in settings.txt, the numbers are in stickaim.txt and followed while the game runs. Included by vipatch.c. */
#ifndef LEONIDA_STICK_AIM_H
#define LEONIDA_STICK_AIM_H

#define STICK_AIM "Better aim"                 /* in settings.txt */
#define SA_BOX  0xE826700u
#define SA_FILE DIR_ "/stickaim.txt"
#define SA_STEP 0.0436332313f                        /* radians a second for each percent of the two speeds: 2.5 degrees */
struct sa_set { uint32_t on; float full, dead, share, cross; uint32_t invert; float full_up, ease, boost, rise, boost_up, zone, tweak, hint; };
struct sa_rest { uint32_t n; float heading, pitch; uint32_t pad; };
struct sa_box { struct sa_set set; uint32_t frames, turned, lost[2]; uint64_t then, camera; float left[2]; struct sa_rest others[5]; uint64_t strange;   /* asm/stick_aim.asm */
                uint32_t kind, rode, braked, pad; float eased, boosted; uint32_t tweaked; float moved[2]; uint32_t freed; float last[2], added[2]; uint32_t kept, let_go; };
_Static_assert(sizeof(struct sa_box) == 0xF8 && offsetof(struct sa_box, last) == 0xE0 && offsetof(struct sa_box, kept) == 0xF0 && offsetof(struct sa_box, frames) == 0x38 && offsetof(struct sa_box, then) == 0x48 &&
               offsetof(struct sa_box, others) == 0x60 && offsetof(struct sa_box, kind) == 0xB8 && offsetof(struct sa_box, eased) == 0xC8 && offsetof(struct sa_box, tweaked) == 0xD0, "layout of asm/stick_aim.asm");
/* The numbers, named as Fortnite names them: the first twelve have a row, the slots of their values follow each other. The preset is not in the
   file: it is the one whose numbers the first eight have, 0 = none of them. The last two are only in the file. */
enum { SA_SPEED_X, SA_SPEED_Y, SA_BOOST_X, SA_BOOST_Y, SA_RAMP, SA_DAMP, SA_CURVE, SA_DEAD, SA_PRESET, SA_TWEAK, SA_ZONE, SA_OFFSET, SA_ROWS, SA_STRAIGHT = SA_ROWS, SA_WATCH, SA_HINT, SA_KEEP, SA_N };
static const struct { const char *name, *key, *said; int least, most; uint32_t title; } SA_IS[SA_N] = {
    { "ads_look_horizontal_speed", "vip_ads_speed_x", "ADS Look Horizontal Speed", 5, 100, OWNTOG_TITLE_78 },
    { "ads_look_vertical_speed", "vip_ads_speed_y", "ADS Look Vertical Speed", 5, 100, OWNTOG_TITLE_79 },
    { "ads_turning_horizontal_boost", "vip_ads_boost_x", "ADS Turning Horizontal Boost", 0, 100, OWNTOG_TITLE_80 },
    { "ads_turning_vertical_boost", "vip_ads_boost_y", "ADS Turning Vertical Boost", 0, 100, OWNTOG_TITLE_81 },
    { "ads_turning_boost_ramp_time", "vip_ads_ramp", "ADS Turning Boost Ramp Time", 0, 100, OWNTOG_TITLE_82 },
    { "look_dampening_time", "vip_look_dampening", "Look Dampening Time", 0, 50, OWNTOG_TITLE_83 },
    { "look_input_curve", "vip_look_curve", "Look Input Curve", 0, 1, OWNTOG_TITLE_84 },
    { "right_stick_deadzone", "vip_right_deadzone", "Right Stick Deadzone", 0, 50, OWNTOG_TITLE_85 },
    { NULL, "vip_aim_preset", "ADS Sensitivity Preset", 0, 3, OWNTOG_TITLE_86 },
    { "tweak_zone_aiming", "vip_tweak_aiming", "Tweak Zone Aiming", 0, 1, OWNTOG_TITLE_87 },
    { "tweak_zone", "vip_tweak_zone", "Tweak Zone", 0, 100, OWNTOG_TITLE_88 },
    { "tweak_offset", "vip_tweak_offset", "Tweak Offset", 0, 100, OWNTOG_TITLE_89 },
    { "straight", NULL, NULL, 0, 50, 0 }, { "watch", NULL, NULL, 0, 1, 0 }, { "assist_stick", NULL, NULL, 0, 100, 0 }, { "keep_turn", NULL, NULL, 0, 1, 0 },
};
#define SA_VALUES OWNTOG_VAL_78
_Static_assert(OWNTOG_VAL_89 == SA_VALUES + 4 * (SA_ROWS - 1), "the values of the rows follow each other");
static const int SA_SETS[3][SA_PRESET] = { { 15, 15, 40, 15, 20, 10, 1, 5 }, { 20, 20, 50, 20, 20, 5, 1, 5 }, { 30, 30, 60, 30, 10, 0, 1, 5 } };   /* Slow, Medium = as it comes, Fast */
static int g_sa[SA_N] = { 20, 20, 50, 20, 20, 5, 1, 5, 2, 0, 60, 10, 7, 0, 0, 1 };
static int sa_preset(void) { for (int k = 0; k < 3; k++) if (!memcmp(g_sa, SA_SETS[k], sizeof SA_SETS[k])) return k + 1; return 0; }
static int64_t g_sa_file;                            /* stickaim.txt's time when it was read, 0 = never */
static int g_sa_row[SA_ROWS], g_sa_shown, g_sa_failed, g_st_failed;   /* what the rows showed, once they were seen; the code did not go in: said once */
static struct sa_box g_sa_then;                      /* at the last line in the log */
static int g_sa_looks, g_sa_seen;

static void sa_new_game(void) { g_sa_shown = g_sa_failed = g_st_failed = g_sa_looks = g_sa_seen = 0; memset(&g_sa_then, 0, sizeof g_sa_then); }
static int sa_get(void) { int i = cfg_index(STICK_AIM); return i < 0 ? -1 : g_on[i]; }
static int sa_set(int v) { int i = cfg_index(STICK_AIM); if (i < 0 || (v && (!g_own || g_sa_failed))) return -1; g_on[i] = v; return 0; }   /* sa_tick follows */
static int gyro_wanted(void) { int i = cfg_index("Gyro aim"); return i >= 0 && g_on[i]; }

static void sa_read(void) {
    struct stat st;
    int64_t at = stat(SA_FILE, &st) ? 1 : (int64_t)st.st_mtime;
    if (at == g_sa_file) return;
    FILE *f = fopen(SA_FILE, "r");
    if (!f && (f = fopen(SA_FILE, "w"))) {
        fprintf(f, "# Leonida Enhanced Better Aim: LEONIDA tab > Aim. Changes here count at once. All but the last four are rows.\n"
                   "# ads_look_..._speed = 5 to 100 percent: how fast the view turns with the stick at its rim, 2.5 degrees a second for each percent.\n"
                   "# ads_turning_..._boost = 0 to 100: added to the speed with the stick at its rim, the same percent; ads_turning_boost_ramp_time until it is whole.\n"
                   "# look_dampening_time = 0 to 50: from a standing view to the expected speed. It always stops at once. Both times in hundredths of a second.\n"
                   "# look_input_curve = 0 linear, 1 exponential. right_stick_deadzone = 0 to 50 percent of the stick's way that is ignored.\n"
                   "# tweak_zone_aiming = 1: small stick movements move the aim itself, and it goes back with the stick. tweak_zone = 0 to 100 percent of the\n"
                   "# stick's way behind the dead zone in which they do, 0 = the dead zone alone. tweak_offset = 0 to 100 tenths of a degree, how far.\n"
                   "# straight = percent, 0 to 50: a way this near to straight up, down, left or right becomes straight (7 = 4 degrees). 0 = off.\n"
                   "# watch = 1: changes nothing, the stick stays the game's, and payload.log says how far the game turns the camera while you aim.\n"
                   "# assist_stick = 0 to 100 percent of the stick that the game still gets while you move it: its aim assist needs that. It turns a little by it too.\n"
                   "# keep_turn = 1: in the sights the game takes the turn of your stick back at times, and the view stands still: then it is put back. 0 = off.\n");
        for (int i = 0; i < SA_N; i++) if (SA_IS[i].name) fprintf(f, "%s=%d\n", SA_IS[i].name, g_sa[i]);
        fclose(f);
        at = stat(SA_FILE, &st) ? 1 : (int64_t)st.st_mtime;
        f = NULL;
    }
    g_sa_file = at;
    if (!f) return;
    char b[160];
    while (fgets(b, sizeof b, f)) {
        char *k = b; while (*k == ' ' || *k == '\t') k++;
        char *is = strchr(k, '=');
        if (*k == '#' || !is) continue;
        int v = atoi(is + 1);
        for (int i = 0; i < SA_N; i++) if (SA_IS[i].name && keyis(k, SA_IS[i].name) && strchr(" \t=", k[strlen(SA_IS[i].name)])) g_sa[i] = v < SA_IS[i].least ? SA_IS[i].least : v > SA_IS[i].most ? SA_IS[i].most : v;
    }
    fclose(f);
    g_sa[SA_PRESET] = sa_preset();
    lg(STICK_AIM ": speed %d / %d, boost %d / %d in %d, dampening %d, %s, dead zone %d, straight %d, preset %d, %d%% for the assist%s", g_sa[SA_SPEED_X], g_sa[SA_SPEED_Y], g_sa[SA_BOOST_X], g_sa[SA_BOOST_Y],
       g_sa[SA_RAMP], g_sa[SA_DAMP], g_sa[SA_CURVE] ? "exponential" : "linear", g_sa[SA_DEAD], g_sa[SA_STRAIGHT], g_sa[SA_PRESET], g_sa[SA_HINT], g_sa[SA_WATCH] ? ", only watching" : "");
}
static void sa_rows(void) {
    uint32_t v[SA_ROWS];
    int here = g_tab_ready;
    for (int i = 0; here && i < SA_ROWS; i++) here = row_here(SA_IS[i].title, joaat_l(SA_IS[i].key));
    if (!here || phys_rw(g_base + SA_VALUES, v, sizeof v, 0)) { g_sa_shown = here && g_sa_shown; return; }
    if (!v[SA_SPEED_X]) g_sa_shown = 0;                                /* the menu never gives a speed of 0: empty rows, a new game */
    int was[SA_ROWS], bad = 0, picked = 0;
    memcpy(was, g_sa, sizeof was);
    for (int i = 0; g_sa_shown && i < SA_ROWS; i++) {
        if ((int)v[i] == g_sa_row[i]) continue;
        g_sa[i] = (int)v[i] < SA_IS[i].least ? SA_IS[i].least : v[i] > (uint32_t)SA_IS[i].most ? SA_IS[i].most : (int)v[i];
        if (i == SA_PRESET) picked = g_sa[i];
        check_row(SA_IS[i].said, "changed");
    }
    if (picked) memcpy(g_sa, SA_SETS[picked - 1], sizeof SA_SETS[0]);
    for (int i = 0; i < SA_ROWS; i++) {                               /* no message on the screen: the row shows the number, and a slider would send one for each step */
        if (g_sa[i] == was[i] || i == SA_PRESET) continue;
        bad |= file_set(SA_FILE, SA_IS[i].name, g_sa[i]);
        lg("%s row: %d%s", SA_IS[i].said, g_sa[i], bad ? " (" SA_FILE " NOT written)" : "");
    }
    struct stat st;
    if (!bad && memcmp(was, g_sa, sizeof was) && !stat(SA_FILE, &st)) g_sa_file = (int64_t)st.st_mtime;
    g_sa[SA_PRESET] = sa_preset();
    for (int i = 0; i < SA_ROWS; i++) v[i] = (uint32_t)g_sa[i];        /* also when the file was edited */
    if (g_sa_shown && !memcmp(v, g_sa_row, sizeof v)) return;
    if (phys_rw(g_base + SA_VALUES, v, sizeof v, 1)) return;
    memcpy(g_sa_row, v, sizeof v); g_sa_shown = 1;
}
/* Every 30 s with something to say: how far heading and pitch moved from one frame to the next beyond our turn, in degrees a frame. Aiming with the
   stick ours, 0 means that nothing else turns the camera; with watch=1, in a vehicle and without L2 the game's own stick is in it. Straight up or
   down, sideways should be 0 in both: aiming and not aiming side by side. Nothing with Gyro Aim on, its turn is in it too. */
static void sa_report(const struct sa_box *b) {
    static const char *const WHEN[5] = { "aiming, stick in the middle", "aiming, stick straight up or down", "aiming, stick another way", "aiming in a vehicle, stick in the middle",
                                         "not aiming, stick straight up or down" };
    uint32_t more = 0;
    for (int k = 0; k < 5; k++) more += b->others[k].n - g_sa_then.others[k].n;
    if (++g_sa_looks < 30 || !more) return;
    lg(STICK_AIM ": had the stick in %u frames (+%u), %u without a camera we know; in a vehicle %u aiming frames, %u without one, %u with L2 and no weapon up",
       b->turned, b->turned - g_sa_then.turned, b->lost[0], b->rode, b->lost[1], b->braked);
    if (b->strange) lg(STICK_AIM ": the last other camera is of class rva %llx", (unsigned long long)(b->strange - g_base));
    for (int k = 0; k < 5 && !gyro_wanted(); k++) {
        const struct sa_rest *o = &b->others[k], *was = &g_sa_then.others[k];
        float part = 57.29578f / (float)(o->n - was->n);
        if (o->n != was->n) lg(STICK_AIM ": %s, %s: %.4f sideways, %.4f up / down, degrees a frame (%u frames)", b->set.on == 2 ? "only watching" : "beyond our turn", WHEN[k],
                               (double)((o->heading - was->heading) * part), (double)((o->pitch - was->pitch) * part), o->n - was->n);
    }
    g_sa_then = *b; g_sa_looks = 0;
}
/* Once a second, with the own block there and before gy_tick. */
static void sa_tick(void) {
    int want = sa_get() == 1;
    if (want || g_tab_ready) sa_read();
    sa_rows();
    if (!g_sa_seen) {                                                 /* an earlier run of Leonida can have left it on in this game */
        if (phys_rw(g_base + SA_BOX, &g_sa_then, sizeof g_sa_then, 0)) return;
        g_sa_seen = 1;
    }
    int st = want || g_sa_then.set.on ? live_state(gGY + 1, N_LINES(gGY) - 1) : 0;
    if (want && st < 1 && !g_sa_failed && (st < 0 || live_write(gGY + 1, N_LINES(gGY) - 1, 1))) {
        g_sa_failed = 1;
        if (g_own_gone) return;
        lg(STICK_AIM ": NOT switched on (bytes not as expected)");
        notify("Better Aim: not switched on (see payload.log)");
    }
    if (g_own_gone || g_sa_failed || (!want && !g_sa_then.set.on)) return;
    if (IS_HERE(gST) && !g_st_failed && live_state(gST, N_LINES(gST)) != want && live_write(gST, N_LINES(gST), want)) {   /* without it the sights stop at the game's limit, and the game may hold the view */
        g_st_failed = 1;
        if (g_own_gone) return;
        lg(STICK_AIM ": the sights keep the game's limit (bytes not as expected)");
    }
    int inv = fc_inverted();
    struct sa_box b;
    if (phys_rw(g_base + SA_BOX, &b, sizeof b, 0)) return;
    struct sa_set w = { .on = want ? 1u + (uint32_t)g_sa[SA_WATCH] : 0u, .full = (float)g_sa[SA_SPEED_X] * SA_STEP, .full_up = (float)g_sa[SA_SPEED_Y] * SA_STEP,
                        .dead = (float)g_sa[SA_DEAD] * 0.01f, .share = g_sa[SA_CURVE] ? 0.25f : 1.0f, .cross = (float)g_sa[SA_STRAIGHT] * 0.01f,
                        .ease = 100 / (g_sa[SA_DAMP] ? (float)g_sa[SA_DAMP] : 0.01f), .rise = 100 / (g_sa[SA_RAMP] ? (float)g_sa[SA_RAMP] : 0.01f),
                        .boost = (float)g_sa[SA_BOOST_X] / (float)g_sa[SA_SPEED_X], .boost_up = (float)g_sa[SA_BOOST_Y] / (float)g_sa[SA_SPEED_Y],
                        .zone = 0.01f + 1.27f * ((float)g_sa[SA_DEAD] + (float)(g_sa[SA_ZONE] * (100 - g_sa[SA_DEAD])) * 0.01f), .tweak = g_sa[SA_TWEAK] ? (float)g_sa[SA_OFFSET] * 0.00174532925f : 0.0f, .hint = 1.27f * (float)g_sa[SA_HINT], .invert = (inv < 0 ? b.set.invert & 3 : (uint32_t)inv) | (g_sa[SA_KEEP] ? 4u : 0u) };
    if (memcmp(&b.set, &w, sizeof w) && phys_rw(g_base + SA_BOX, &w, sizeof w, 1)) return;
    g_sa_then.set = w;
    if (!want) {                                                      /* the stick is the game's again; the code goes when Gyro Aim is off too */
        if (!gyro_wanted() && st == 1 && !live_write(gGY + 1, N_LINES(gGY) - 1, 0)) lg(STICK_AIM ": our code is out");
        return;
    }
    check_ran(STICK_AIM, b.frames);
    check_value(STICK_AIM, b.turned || g_sa[SA_WATCH] ? CHECK_OK : CHECK_WAITS, "it had the stick in %u of %u frames, %u in the sights without limit, turns put back %u, holds let go %u, %u without a camera we know; look %s", b.turned, b.frames, b.freed, b.kept, b.let_go, b.lost[0],
                inv < 0 ? "not read" : inv == 3 ? "both inverted" : inv == 2 ? "left / right inverted" : inv ? "up / down inverted" : "not inverted");
    sa_report(&b);
}
#endif
