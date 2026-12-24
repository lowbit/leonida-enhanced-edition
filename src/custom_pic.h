/* Custom's own picture in the radio wheel, as every picture of ours made and shown by own_pic.h: which key the wheel gets for it, and the cover of the
   playlist that plays. Included by radio_runtime.h, which has the playlists (fic_*). */
#ifndef LEONIDA_CUSTOM_PIC_H
#define LEONIDA_CUSTOM_PIC_H

/* The wheel gets a station's picture as a key, from the table of stations' names and pictures ([RADIO_OBJECT] +8, u16 count +0x10). Custom's line gets the
   key of another station's picture with Custom's own bit changed (own_pic.h BP_MARK). Any station will do, if the file is in this copy: the game loads and measures
   that one, the station itself keeps its own key and picture, and only for Custom's key ours is handed over. */
struct cu_line { uint32_t station, name; uint64_t key; uint32_t a, b; };
_Static_assert(sizeof(struct cu_line) == 0x18, "a line of the game's table of stations");
#define CU_LINES 64
static int g_ip_px = -2;                     /* folder whose pixels the picture holds; -1 = an earlier payload's, not known, -2 = nothing known yet */
static int g_cu;                             /* 0 not yet, 1 our key is in the table, -1 not possible in this game */
static const char *g_cu_said;                /* as last told */
static int64_t g_cu_t;
static void cu_say(int ok, const char *what, const struct bp_shown *t) {
    if (g_cu_said != what) lg("Custom's picture: %s", what);
    g_cu_said = what;
    check_value("Custom's picture", ok, "%s; asked for %u times, handed over %u times, refused %u times", what, t->asked, t->handed, t->refused);
}
/* The table as it is now: Custom's line (at: where it is), and if wanted the picture of the first other station whose file is there (0 = none). 0 = read */
static int cu_table(uint64_t *at, uint64_t *key, uint64_t *other) {
    struct cu_line l[CU_LINES]; uint64_t obj, tab; uint16_t n;
    *at = *key = 0; if (other) *other = 0;
    if (phys_rw(g_base + RADIO_OBJECT, &obj, 8, 0) || !obj || rc_rd(obj + 8, &tab, 8) || !tab || rc_rd(obj + 0x10, &n, 2) || !n || n > CU_LINES || rc_rd(tab, l, n * sizeof *l)) return -1;
    for (int i = 0; i < n; i++) {
        if (l[i].station == RI_HASH) { *at = tab + i * sizeof *l + offsetof(struct cu_line, key); *key = l[i].key; }
        else if (other && !*other && bp_file(l[i].key)) *other = l[i].key;
    }
    return *at ? 0 : -1;
}
static int cu_alive(const struct bp_shown *t) {   /* our texture is still our image's, and somebody holds it */
    uint16_t owners;
    return t->texture && ic_check_tex_of("Custom's picture", t->image, t->ui) == t->texture && !rc_rd(t->texture + 0x46, &owners, 2) && owners >= 2;
}
/* folder switch: copy the folder's 128x128 RGBA into OUR shown picture's pixel memory. Console 2026-12-04 (peeka /
   pokea): grcTexture +0x18 = pixel memory, linear RGBA, pitch 512, 64 KB, identical to the uploaded rows; a write shows
   at once even with the wheel open. Only our own picture is written (validated first: alive, 128x128). */
static void ip_folder_changed(void) {
    struct bp_state s;
    if (g_cu != 1 || bp_rd(g_base + BP_S, &s, sizeof s) || !cu_alive(&s.item[PIC_CUSTOM])) return;
    uint64_t g = s.item[PIC_CUSTOM].texture, mem = 0;
    /* console 2026-12-04: the pixel memory is not always 4 KB aligned (1061e2ac00), so instead of guessing from the
       address, check its CONTENT: first and last row must be exactly the pixels we put in (folder g_ip_px) */
    if (!tex_dims_ok(g, 1) || rc_rd(g + 0x18, &mem, 8) || mem < 0x100000000ull || (mem & 0xFF)) {
        lg("Radio folders: picture memory not found (%llx): icon stays", (unsigned long long)mem); return;
    }
    int bgra = !access(RADIO_DIR "/icon-bgra.txt", F_OK);
    static uint8_t buf[128 * 512], want[512], got[512];
    /* g_ip_px first (-1 = the VI icon); then every other folder (console 2026-12-04: after a payload swap mid-game the
       shown picture still holds the folder the EARLIER payload wrote) */
    int hit = -2;
    for (int i = -1; i < g_fic_n && hit < -1; i++) {
        int k = i < 0 ? g_ip_px : i;
        if (i >= 0 && k == g_ip_px) continue;
        const uint8_t *old = fic_pixels(k); int ok = 1;
        for (int rr = 0; rr < 128 && ok; rr += 127) {
            memcpy(want, old + rr * 512, 512);
            if (bgra) for (int x = 0; x < 512; x += 4) { uint8_t t = want[x]; want[x] = want[x + 2]; want[x + 2] = t; }
            if (rc_rd(mem + (uint64_t)rr * 512, got, 512) || memcmp(want, got, 512)) ok = 0;
        }
        if (ok) hit = k;
    }
    if (hit < -1) { lg("Radio folders: memory %llx is not one of our pictures: icon stays", (unsigned long long)mem); return; }
    if (hit != g_ip_px) { lg("Radio folders: shown picture is folder %d (an earlier payload's), not %d", hit, g_ip_px); g_ip_px = hit; }
    const uint8_t *px = fic_pixels(g_fold);
    memcpy(buf, px, sizeof buf);
    if (bgra) for (size_t i = 0; i < sizeof buf; i += 4) { uint8_t t = buf[i]; buf[i] = buf[i + 2]; buf[i + 2] = t; }
    int r = phys_rw(mem, buf, sizeof buf, 1);    /* not kernel_proc_copyin (see the pixel writes in ic_fill_with) */
    if (!r) g_ip_px = g_fold;
    lg("Radio folders: folder %d picture written into the shown icon (%llx) rc %d", g_fold, (unsigned long long)mem, r);
}
/* What Custom's line gets: NULL = our key (s->custom), else why it is empty, and in *ok how bad that is. other: a station's picture whose file is there */
static const char *cu_ready(struct bp_state *s, uint64_t other, int *ok) {
    static uint8_t px[128 * 128 * 4];
    const struct bp_shown *t = &s->item[PIC_CUSTOM];
    *ok = CHECK_WAITS;
    if (!t->texture) {
        if (!g_fic_loaded) return "the playlists are not known yet";
        if (g_ip_px == -2) {
            memcpy(px, fic_pixels(g_fold), sizeof px);
            g_ip_px = s->req && s->which == PIC_CUSTOM ? -1 : g_fold;   /* half made by a Leonida before this one: its pixels may be in */
        }
        if (pic_make(s, PIC_CUSTOM, "Custom's picture", px) >= 0) return "not made yet";   /* made: seen at the next look */
        *ok = CHECK_WRONG;
        return "the game made no texture for it";
    }
    if (t->refused) { *ok = CHECK_WRONG; return "OUR TEXTURE IS GONE"; }   /* the game's side saw it (stub.asm). Not looked at from here: around a rest the game's memory reads wrong for a moment */
    if (g_ip_px == -2) g_ip_px = -1;
    if (s->custom) return NULL;
    /* once a game: the wheel may hold a key made of it. The station's first, then the way in is open */
    if (!other) return "no station's picture is in the game's list of files";
    s->custom = other ^ BP_MARK(PIC_CUSTOM);
    if (BP_PUT(station, other) || BP_PUT(custom, s->custom)) return "our key could not be written";
    lg("Custom's picture: its key is %llx, the file of %llx", (unsigned long long)s->custom, (unsigned long long)other);
    return NULL;
}
/* every 250 ms (ri_tick) from Custom's set-up on until the picture is in, then once a second. The wheel takes a picture when it opens, not while it is open,
   so ours is made before that. Until then, and if it cannot be made, Custom's line is empty: an empty box */
static void ri_picture(void) {
    struct bp_state s; const struct bp_shown *t = &s.item[PIC_CUSTOM]; uint64_t at, key, other = 0; int ok = CHECK_WRONG, first = g_cu != 1;
    if (g_cu < 0 || !g_ri_st || now_ms() < g_cu_t) return;
    memset(&s, 0, sizeof s);
    const char *why = pic_code();
    if (own_gone(g_pid) || (!why && bp_rd(g_base + BP_S, &s, sizeof s))) return;
    if (g_cu == 1 && !s.custom) return;      /* it is in: read wrong, as above */
    if (cu_table(&at, &key, s.custom || !t->texture ? NULL : &other)) { cu_say(CHECK_WAITS, "Custom is not in the game's table of stations", t); return; }
    if (!why) why = cu_ready(&s, other, &ok);
    uint64_t want = why ? 0 : s.custom;
    if (own_gone(g_pid)) return;
    if (key != want) {                       /* the first time, or the game made its table again */
        int r = rc_wr(at, &want, 8);
        lg("Custom's picture: key %llx -> %llx in the table of stations, rc %d", (unsigned long long)key, (unsigned long long)want, r);
        if (r) return;
    }
    if (why) { cu_say(ok, why, t); if (ok == CHECK_WRONG) g_cu = -1; return; }
    g_cu = 1; g_cu_t = now_ms() + 1000;
    cu_say(t->handed ? CHECK_OK : CHECK_WAITS, t->handed ? "drawn" : t->asked ? "asked for, not drawn yet" : "ready, the wheel has not asked for it yet", t);
    if (first && g_ip_px != g_fold) ip_folder_changed();   /* L3 while it was made, or an earlier payload's picture */
}
#endif
