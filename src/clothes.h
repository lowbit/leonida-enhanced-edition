/* No clothing: the payload's side of undress/undress.c. Included by vipatch.c. */
#ifndef LEONIDA_CLOTHES_H
#define LEONIDA_CLOTHES_H

/* No clothing (gNC, undress/undress.c). At a press the game side makes a list of the clothes and waits with taking them off until
   nc_tick has stored it in clothes.txt, together with who is undressed. A new game gets both back. The row goes off only once
   nobody in the game is undressed (hold): the game side dresses them (closing), then nc_tick switches it off. nc_tick also tells the player when
   a press did not work, and logs the counters. */
#define NC_S      0xE813000u
#define NC_FILE   DIR_ "/clothes.txt"
#define NC_PIECES 40
struct ncwho { uint32_t version, stored, count, undressed, left, ped, seen, outfit, since, tries, list[NC_PIECES][3]; };
struct ncst {
    uint32_t frame, held, hide, pressed, handled, pressed_at, undressed, dressed, off_failed, blocked, let_through;
    uint32_t ready, ticked, calls, clothes, worn, loaded, empty, flight, flight_at, committing, early, on_failed, by_itself;
    uint32_t landed, closing, doing, rest[(0x200 - 0x6C) / 4];
    struct ncwho who[2];
    uint32_t garments, listed_on, lost, hold, why;
};
_Static_assert(offsetof(struct ncst, loaded) == 0x40 && offsetof(struct ncst, doing) == 0x68 &&
               offsetof(struct ncst, who) == 0x200 && offsetof(struct ncst, why) == 0x620, "undress.c struct state");
static const char *const NC_WHO[2] = { "Jason", "Lucia" };
static const char *const NC_WHY[] = { "?", "L2 is held", "a wheel or the pause menu is open", "no script of the game ran for half a second",
                                      "the last press is still being done", "no player with an outfit to look at yet" };
static struct ncst g_nc;                           /* as last read */
static struct ncwho g_nc_disk[2];                  /* count, undressed, left and list as in clothes.txt */
static int g_nc_ready;                             /* 0 = not looked at in this game yet, 1 = running, -1 = store failed */
static int g_nc_off_told;                          /* a press while the row is off is in the log */
static uint32_t g_nc_closing;                      /* 1 = the row goes off as soon as nobody in the game is undressed */
static int ncr_get(void) { return g_own ? live_get("No clothing") : -1; }
static const char *nc_busy(void) {                 /* who has to be dressed before the row goes off, NULL = nobody */
    struct ncst s;
    if (phys_rw(g_base + NC_S, &s, sizeof s, 0)) return NULL;
    return s.hold == 1 || s.hold == 2 ? NC_WHO[s.hold - 1] : s.hold || s.doing ? "everybody" : NULL;
}
static void nc_tick(void);
static int ncr_set(int v) {
    if (!v) nc_tick();                             /* what changed in the last second is stored before the row goes off */
    const char *who = v ? NULL : nc_busy();
    if (!who) {
        g_nc_closing = 0;
        int r = live_set("No clothing", v);
        if (v || r || !(who = nc_busy()) || live_set("No clothing", 1)) return r;   /* a press got in just before: on again */
    }
    g_nc_closing = !g_nc_closing;                  /* the row stays on until then; a second try takes it back */
    lg("No clothing row: off %s, to be dressed: %s", g_nc_closing ? "waits" : "taken back", who);
    if (g_nc_closing) notify("No clothing: %s gets dressed first, then it switches off by itself. Whoever you are not playing "
                             "gets dressed when you switch to them.", who);
    else notify("No clothing stays on.");
    return -2;
}
/* clothes.txt: per character a line "Jason <count> <undressed> <left>" and <count> lines of three hex words, then a line "end".
   A file that is not whole counts as none. */
static int nc_parse(FILE *f) {
    char word[8];
    for (int n = 0; n < 2; n++) {
        struct ncwho *w = &g_nc_disk[n];
        if (fscanf(f, "%7s %u %u %u", word, &w->count, &w->undressed, &w->left) != 4 || strcmp(word, NC_WHO[n]) ||
            w->count > NC_PIECES || w->undressed > 1 || (w->undressed && !w->count)) return -1;
        for (uint32_t i = 0; i < w->count; i++)
            if (fscanf(f, "%x %x %x", &w->list[i][0], &w->list[i][1], &w->list[i][2]) != 3) return -1;
    }
    return fscanf(f, "%7s", word) == 1 && !strcmp(word, "end") ? 0 : -1;
}
static void nc_read(void) {
    memset(g_nc_disk, 0, sizeof g_nc_disk);
    FILE *f = fopen(NC_FILE, "r");
    if (!f) return;
    if (nc_parse(f)) { memset(g_nc_disk, 0, sizeof g_nc_disk); lg(NC_FILE ": not readable, no clothes known"); }
    fclose(f);
}
static int nc_write(const struct ncwho *who) {     /* a new file on the disk, then renamed: the old one or the new one, never half */
    FILE *f = fopen(NC_FILE ".new", "w");
    if (!f) return -1;
    int r = 0;
    for (int n = 0; n < 2; n++) {
        r |= fprintf(f, "%s %u %u %u\n", NC_WHO[n], who[n].count, who[n].undressed, who[n].left) < 0;
        for (uint32_t i = 0; i < who[n].count; i++)
            r |= fprintf(f, "%08x %08x %08x\n", who[n].list[i][0], who[n].list[i][1], who[n].list[i][2]) < 0;
    }
    r |= fprintf(f, "end\n") < 0;
    r |= fflush(f) || fsync(fileno(f));
    r |= fclose(f) != 0;
    if (!r && !rename(NC_FILE ".new", NC_FILE)) return 0;
    unlink(NC_FILE ".new");
    return -1;
}
static int nc_same(const struct ncwho *a, const struct ncwho *b) {
    return a->count == b->count && a->undressed == b->undressed && a->left == b->left && !memcmp(a->list, b->list, a->count * sizeof a->list[0]);
}
static void nc_tick(void) {
    struct ncst s;
    if (ncr_get() != 1 || phys_rw(g_base + NC_S, &s, sizeof s, 0)) return;
    g_nc_off_told = 0;
    check_ran("No clothing", s.calls);
    check_value("No clothing", CHECK_OK, "R3 + D-pad Up taken %u times", s.pressed);
    if (!g_nc_ready) {
        nc_read();
        if (!s.loaded) {                           /* a new game: what is stored goes in before the game side starts */
            for (int n = 0; n < 2; n++) {
                s.who[n].count = g_nc_disk[n].count; s.who[n].undressed = g_nc_disk[n].undressed; s.who[n].left = g_nc_disk[n].left;
                memcpy(s.who[n].list, g_nc_disk[n].list, sizeof s.who[n].list);
            }
            s.loaded = 1;
            if (phys_rw(g_base + NC_S + offsetof(struct ncst, who), s.who, sizeof s.who, 1) ||
                phys_rw(g_base + NC_S + offsetof(struct ncst, loaded), &s.loaded, 4, 1)) return;
            lg("No clothing: stored clothes: Jason %u%s, Lucia %u%s pieces", s.who[0].count, s.who[0].undressed ? " (undressed)" : "",
               s.who[1].count, s.who[1].undressed ? " (undressed)" : "");
        }
        g_nc = s;
        g_nc_ready = 1;
        g_nc_closing |= s.closing;                 /* a payload restart takes over what the running game was asked */
    }
    if (s.closing != g_nc_closing) phys_rw(g_base + NC_S + offsetof(struct ncst, closing), &g_nc_closing, 4, 1);
    struct ncwho next[2];
    uint32_t version[2];
    int changed = 0;
    for (int n = 0; n < 2; n++) {                  /* a list caught while it changes waits for the next second */
        uint32_t again = 0;
        version[n] = s.who[n].version;
        int whole = !(version[n] & 1) && s.who[n].count <= NC_PIECES &&
                    !phys_rw(g_base + NC_S + offsetof(struct ncst, who) + (uint32_t)n * sizeof(struct ncwho), &again, 4, 0) && again == version[n];
        next[n] = whole ? s.who[n] : g_nc_disk[n];
        if (!whole) version[n] = s.who[n].stored;
        changed |= !nc_same(&next[n], &g_nc_disk[n]);
    }
    if (changed && nc_write(next)) {
        if (g_nc_ready > 0) lg("No clothing: " NC_FILE " NOT written: nobody gets undressed");
        g_nc_ready = -1;
    } else {
        g_nc_ready = 1;
        for (int n = 0; n < 2; n++) {
            g_nc_disk[n] = next[n];
            if (s.who[n].stored != version[n])
                phys_rw(g_base + NC_S + offsetof(struct ncst, who) + (uint32_t)n * sizeof(struct ncwho) + offsetof(struct ncwho, stored), &version[n], 4, 1);
        }
    }
    if (s.undressed != g_nc.undressed || s.dressed != g_nc.dressed || s.off_failed != g_nc.off_failed || s.on_failed != g_nc.on_failed ||
        s.blocked != g_nc.blocked || s.let_through != g_nc.let_through || s.by_itself != g_nc.by_itself)
        lg("No clothing: undressed %u (failed %u), dressed %u (failed %u, without a press %u); script outfits kept off %u, let through %u",
           s.undressed, s.off_failed, s.dressed, s.on_failed, s.by_itself, s.blocked, s.let_through);
    if (s.why && s.why != g_nc.why) lg("No clothing: R3 + D-pad Up pressed, nothing done: %s", NC_WHY[s.why <= 5 ? s.why : 0]);
    if (s.off_failed != g_nc.off_failed)
        notify(g_nc_ready < 0 ? "No clothing: the clothes could not be stored (see payload.log), so they stay on."
                              : "No clothing: that did not work this time. Try again in a moment.");
    if (s.on_failed != g_nc.on_failed) notify("No clothing: the clothes could not be put back on. Try again, or use a wardrobe.");
    if (s.empty != g_nc.empty)
        notify("No clothing: this outfit has too many pieces to be remembered, so it stays on.");
    g_nc = s;
    /* s.closing: since then the game side takes no press that undresses, so none can have come in after this look */
    if (!g_nc_closing || !s.closing || s.doing || s.hold || live_set("No clothing", 0)) return;
    int i = cfg_index("No clothing"), w = cfg_set("No clothing", 0);
    uint32_t zero = g_nc_closing = 0;
    g_on[i] = g_cfg[i] = 0;
    phys_rw(g_base + NC_S + offsetof(struct ncst, closing), &zero, 4, 1);
    lg("No clothing row: everybody dressed, now off%s", w ? " (settings.txt NOT written)" : "");
    if (w) notify("No clothing off, but settings.txt was not written (see payload.log)"); else switched("No clothing off");
}
/* Every 50 ms: with the row off none of our code sees the buttons, so the log says it. */
static void nc_pad(void) {
    uint32_t held = 0;
    if (g_nc_off_told || phys_rw(g_base + PAD0_HELD, &held, 4, 0) || (held & 0x1400) != 0x1400 || ncr_get() == 1) return;
    g_nc_off_told = 1;
    lg("No clothing: R3 + D-pad Up pressed, but %s", ncr_get() ? "its code is not in the game" : "the row is off");
}
static void nc_new_game(void) { memset(&g_nc, 0, sizeof g_nc); g_nc_ready = g_nc_off_told = 0; }
/* Photo Studio's camera while somebody is undressed (asm/outfit_photo.asm): in and out with the row. */
static void np_tick(void) {
    static int told;
    int on = ncr_get() == 1, st = live_state(gNP, N_LINES(gNP));
    if (st == on || (st < 0 && told)) return;
    int r = st < 0 ? -1 : live_write(gNP, N_LINES(gNP), on);
    told = r != 0;
    lg("No clothing: Photo Studio's check of the clothes %s", r ? "left as it is (other code there, or not written)" : on ? "answered here" : "given back");
}
#endif
