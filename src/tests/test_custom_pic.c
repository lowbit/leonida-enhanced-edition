/* needs: HAS_RADIO */
/* custom_pic.h with own_pic.h and bagpic/bagpic.c: Custom's picture in the radio wheel, alone and with an item's picture made at the same time. The game's
   functions, its memory and the radio's helpers are stand-ins; the ways in (stub.asm) are not compiled here. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#include "../bagpic/bagpic.c"
struct state S;
enum { MADE_MAX = 6 };
static int images, textures, no_image, no_texture;               /* no_...: the n-th is refused */
static _Alignas(8) unsigned char manager[0x50], image[MADE_MAX][0x40], ui[MADE_MAX][0x70], gpu[MADE_MAX][0x50]; static _Alignas(256) unsigned char pixels[MADE_MAX][65536];
u64 make_image(u64 a, u64 b, u64 *size, u64 c, u64 d, u64 e) { assert(a == 1 && b == 1 && *size == 0x8000000080ull && !c && !d && !e && images < MADE_MAX); return ++images == no_image ? 0 : (u64)image[images - 1]; }
u64 make_texture(u64 i, u64 m) {
    int n = (int)((i - (u64)image) / sizeof image[0]); assert(n < images && m == (u64)manager && !AT(i, 0x10, u64)); textures++;
    if (textures == no_texture) return 0;
    AT(i, 0x10, u64) = (u64)ui[n]; AT((u64)gpu[n], 0x46, u16) = 1; AT((u64)gpu[n], 0x18, u64) = (u64)pixels[n]; return (u64)ui[n];
}

#include "data_bagpic.h"
#define RADIO_DIR "/nowhere"
#define RI_HASH 0xFD094486u
enum { FOLDERS = 3, CHECK_WRONG = 0, CHECK_OK, CHECK_WAITS };
static pid_t g_pid = 1; static uint64_t g_base = 0x119d8000, g_ri_st; static int g_fic_loaded, g_fic_n, g_fold; static int64_t the_time; static char logged[32768], checked[256];
static int live, gone, closes, write_fails, writes; static uint64_t the_manager; static unsigned char cover[FOLDERS + 1][65536];   /* the last: the built-in one */
static int64_t now_ms(void) { return the_time; }
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
#define lg_step lg
static void check_value(const char *w, int ok, const char *f, ...) { assert(!strcmp(w, "Custom's picture")); int n = sprintf(checked, "%d ", ok); va_list v; va_start(v, f); vsnprintf(checked + n, sizeof checked - (size_t)n, f, v); va_end(v); }
static int own_gone(pid_t p) { (void)p; return gone; }

/* the game's data: its list of files, its table of stations */
struct station { uint32_t hash, name; uint64_t key; uint32_t a, b; };
static uint8_t fast; static uint16_t many[4096]; static uint64_t *files[4096], *packs[256], pack3[4], keys3[8], parts[4096][8]; static int nkeys;
enum { STATIONS = 24, AT_CUSTOM = 13, AT_FIRST = 2, AT_VAULT = 20 };
static struct station table[STATIONS], table2[STATIONS + 4], *the_table, all[STATIONS]; static int the_n;
static struct { uint64_t a; struct station *t; uint16_t n; } radio, *the_radio;
#define KEY(i) (0x8877665544332211ull + (uint64_t)(i) * 0x0101000000800001ull)
#define OURS (KEY(AT_FIRST) ^ 0x8000)
static void file(uint64_t key) { uint32_t i = key & 0xFFF; keys3[nkeys] = key; parts[i][many[i]] = key >> 23 | 3ull << 41 | (uint64_t)nkeys++ << 49; many[i]++; files[i] = parts[i]; }
static uint8_t *at(uint64_t a) {
    uint64_t r = a - g_base;
    if (a < g_base || r >= 0x10000000) return (uint8_t *)a;                /* the game's heap */
    if (r >= 0xE81A000 && r < 0xE81A000 + sizeof S) return (uint8_t *)&S + (r - 0xE81A000);
    if (r == RADIO_OBJECT) return (uint8_t *)&the_radio;
    if (r == BP_FILES_FAST) return &fast;
    if (r >= BP_FILES_N && r < BP_FILES_N + sizeof many) return (uint8_t *)many + (r - BP_FILES_N);
    if (r >= BP_FILES && r < BP_FILES + sizeof files) return (uint8_t *)files + (r - BP_FILES);
    if (r >= BP_PACKS && r < BP_PACKS + sizeof packs) return (uint8_t *)packs + (r - BP_PACKS);
    fprintf(stderr, "no such place %llx\n", (unsigned long long)r); abort();
}
static int phys_rw(uint64_t a, void *p, size_t n, int w) {
    assert(!gone);
    if (w && write_fails && !--write_fails) { gone = closes; closes = 0; return -1; }
    if (w && (a < g_base || a - g_base >= 0x10000000)) assert(n == 65536 && a >= (u64)pixels && a < (u64)(pixels + MADE_MAX));
    memcpy(w ? (void *)at(a) : p, w ? p : (void *)at(a), n);
    return 0;
}
static int rc_rd(uint64_t a, void *p, size_t n) { assert(!gone); memcpy(p, (void *)a, n); return 0; }
static int rc_wr(uint64_t a, const void *p, size_t n) {          /* a texture's owners, or the key in Custom's line: none, or ours with everything ready */
    assert(!gone);
    if (write_fails && !--write_fails) return -1;
    if (n == 8) { uint64_t k; memcpy(&k, p, 8); assert(a == (u64)&the_table[AT_CUSTOM].key && (!k || (k == S.custom && S.station && S.item[CUSTOM].texture))); writes++; } else assert(n == 2 && a >= (u64)gpu && a < (u64)(gpu + MADE_MAX));
    memcpy((void *)a, p, n); return 0;
}
#define N_LINES(g) (sizeof g / sizeof g[0])
#define live_state(g, n) ((void)(g), live)
static int gone_at_write;
#define live_write(g, n, on) ((void)(g), gone_at_write ? (gone_at_write = 0, gone = 1, -1) : (live = 1, 0))
static uint64_t ic_tm(void) { return the_manager; }
static int ic_fill_with(const char *w, uint64_t im, const uint8_t *px) { (void)w; assert(im && !AT(im, 0x10, u64)); memcpy(pixels[(im - (u64)image) / sizeof image[0]], px, 65536); return 0; }
static int other_texture;
static uint64_t ic_check_tex_of(const char *w, uint64_t im, uint64_t t) { (void)w; return t && AT(im, 0x10, u64) == t ? (u64)gpu[(t - (u64)ui) / sizeof ui[0] + (unsigned)other_texture] : 0; }
static int tex_dims_ok(uint64_t t, int want) { return t && want; }
static const uint8_t *fic_pixels(int k) { return cover[k >= 0 && k < g_fic_n ? k : FOLDERS]; }
#include "../own_pic.h"
#include "../custom_pic.h"
_Static_assert(sizeof(struct state) == sizeof(struct bp_state) && offsetof(struct state, custom) == offsetof(struct bp_state, custom) && offsetof(struct state, station) == offsetof(struct bp_state, station) && (int)CUSTOM == PIC_CUSTOM &&
               (int)PICTURES == PIC_N && sizeof(struct station) == sizeof(struct cu_line), "the same");

static void next_leonida(void) { memset(&g_pic, 0, sizeof g_pic); g_cu = 0; g_cu_said = NULL; g_cu_t = 0; g_ip_px = -2; }   /* or radio_new_game */
static void game(void) {
    memset(&S, 0, sizeof S); g_pid++; next_leonida(); images = textures = no_image = no_texture = live = gone = write_fails = writes = nkeys = 0; logged[0] = checked[0] = 0; the_manager = (u64)manager;
    memset(manager, 0, sizeof manager); memset(image, 0, sizeof image); memset(gpu, 0, sizeof gpu); memset(many, 0, sizeof many); fast = 1; pack3[2] = (u64)keys3; packs[3] = pack3;
    for (int k = 0; k <= FOLDERS; k++) memset(cover[k], 10 + k, sizeof cover[k]);
    for (int i = 0; i < STATIONS; i++) table[i] = (struct station){ i == AT_CUSTOM ? RI_HASH : 0x1000u + (uint32_t)i, 7, i ? KEY(i) : 0, 8, 9 };
    file(KEY(AT_FIRST)); file(KEY(5)); file(KEY(AT_VAULT)); memcpy(all, table, sizeof all);
    the_table = table; the_n = STATIONS; radio.t = table; radio.n = STATIONS; the_radio = &radio; g_ri_st = 5; g_fic_loaded = 1; g_fic_n = FOLDERS; g_fold = 1;
}
static void drawn(void) { if (S.req & 1) work(); }
static void look(void) { the_time += 250; ri_picture(); }
static void looks(int n) { while (n--) { drawn(); look(); } }
/* the stations' lines are the game's, but for Custom's key */
static int line(uint64_t key) { for (int i = 0; i < STATIONS; i++) if (i != AT_CUSTOM ? memcmp(&the_table[i], &all[i], sizeof all[0]) : the_table[i].key != key || memcmp(&the_table[i], &all[i], 8) || the_table[i].a != 8) return 0; return 1; }
static int shows(int k) { return !memcmp((void *)AT(S.item[CUSTOM].texture, 0x18, u64), cover[k], 65536); }
static int right(int k) { return line(OURS) && S.custom == OURS && S.station == KEY(AT_FIRST) && g_cu == 1 && shows(k) && AT(S.item[CUSTOM].texture, 0x46, u16) == 2 && checked[0] != '0'; }
#define SAYS(t) (strstr(logged, t) && strstr(checked, t))
#define ALL 12                                                   /* looks after which it is in */

int main(void) {
    int i;
    /* the whole way: the line is empty until the picture is ready, and no other station's line ever changes */
    game(); look(); assert(line(0) && writes == 1 && S.req == 1 && SAYS("not made yet") && live); look(); assert(!images && writes == 1);
    drawn(); look(); assert(images == 1 && S.req == 3 && line(0) && !S.custom); AT((u64)manager, 0x48, u64) = 5; drawn(); look(); assert(!textures); AT((u64)manager, 0x48, u64) = 0;
    drawn(); look(); assert(textures == 1 && S.item[CUSTOM].texture && line(0)); look(); assert(right(1) && writes == 2 && SAYS("ready, the wheel has not asked"));
    assert((OURS & 0xFFF) == (KEY(AT_FIRST) & 0xFFF) && OURS >> 23 == KEY(AT_FIRST) >> 23); for (i = 0; i < BP_N; i++) assert(!(BP_MARK(i) & 0x8000));
    looks(40); assert(writes == 2 && images == 1 && right(1)); S.item[CUSTOM].asked = 1; looks(4); assert(SAYS("asked for, not drawn yet")); S.item[CUSTOM].handed = 1; looks(8); assert(SAYS("drawn") && checked[0] == '1' && !strstr(strstr(logged, ": drawn") + 1, ": drawn"));
    /* a save is loaded: the table as the game has it, at the same place, at another one, with other stations first and the file of ours gone for a while */
    memcpy(table, all, sizeof table); looks(4); assert(right(1) && writes == 3);
    memcpy(table2, all, sizeof all); radio.t = the_table = table2; looks(4); assert(right(1) && writes == 4); memcpy(table, all, sizeof all); radio.t = the_table = table; table[0].key = all[0].key = KEY(5); fast = 0; looks(4); assert(right(1)); fast = 1; looks(4); assert(right(1) && writes == 5);
    the_radio = 0; looks(4); assert(SAYS("not in the game's table") && checked[0] == '2'); the_radio = &radio; radio.n = 0; looks(1); radio.n = 65; looks(1); radio.n = AT_CUSTOM; looks(1); assert(writes == 5); radio.n = STATIONS; radio.t = 0; looks(1); radio.t = table; looks(4); assert(right(1));
    g_ri_st = 0; memcpy(table, all, sizeof table); looks(8); assert(line(all[AT_CUSTOM].key)); g_ri_st = 9; looks(4); assert(right(1));   /* the stations are made again: nothing until Custom is set up again */
    /* no station with a file; Custom's own does not count, nor a key of nothing */
    game(); nkeys = 0; memset(many, 0, sizeof many); file(KEY(AT_CUSTOM)); looks(ALL); assert(line(0) && !S.custom && !S.station && SAYS("no station's picture")); file(KEY(AT_FIRST)); looks(4); assert(right(1));
    game(); fast = 0; looks(ALL); assert(line(0) && !S.custom); fast = 1; looks(1); assert(right(1));
    /* the playlists are not known yet; the UI is not up yet */
    game(); g_fic_loaded = 0; looks(ALL); assert(line(0) && !S.req && SAYS("playlists")); g_fic_loaded = 1; g_fold = 2; looks(ALL); assert(right(2));
    game(); the_manager = 0; looks(ALL); assert(line(0) && !S.req); the_manager = (u64)manager; looks(ALL); assert(right(1)); game(); g_ri_st = 0; looks(ALL); assert(!writes && !live && !logged[0]);
    /* L3 at any time: before, while it is made, after; one look later the picture is that of the playlist */
    for (i = 0; i < ALL; i++) { game(); looks(i); g_fold = 2; ip_folder_changed(); looks(ALL); assert(right(2)); g_fold = 0; ip_folder_changed(); assert(right(0)); g_fold = 5; ip_folder_changed(); assert(right(FOLDERS)); g_fold = 1; ip_folder_changed(); assert(right(1)); }
    game(); looks(ALL); memset(pixels[0], 77, 65536); g_fold = 2; ip_folder_changed(); looks(8); assert(pixels[0][5] == 77 && strstr(logged, "not one of our pictures") && !strstr(strstr(logged, "not one of our pictures") + 5, "not one of our pictures"));
    /* the next Leonida in the same game, wherever the last one was, with another playlist */
    for (int stop = 0; stop < ALL; stop++) for (int half = 0; half < 2; half++) {
        game(); looks(stop); if (half) drawn(); next_leonida(); g_fold = 2; looks(ALL); assert(right(2) && images == 1 && textures == 1 && writes == 2); next_leonida(); g_fold = 2; looks(ALL); assert(right(2) && writes == 2);
        next_leonida(); g_fold = 5; looks(ALL); assert(right(FOLDERS)); next_leonida(); g_fold = 0; ip_folder_changed(); looks(ALL); assert(right(0) && !strstr(logged, "not one of"));   /* the built-in one was shown */
    }
    /* an item's picture is made at the same time, begun before or after: one after the other, each its own, and whoever looks helps both on */
    static const unsigned char bag[65536] = { 3, 1, 4 }; struct bp_state s;
#define ITEM(i) (memcpy(&s, &S, sizeof s), pic_make(&s, i, "bag", bag))
    for (int start = 0; start < ALL; start++) for (int stops = 0; stops < 2; stops++) {
        game(); int r = 0; assert(!pic_code()); if (stops) ITEM(0);
        for (i = 0; i < 40; i++) { drawn(); if (i >= start && !(i % 3)) ri_picture(); the_time += 250; if (i < start || !stops) { r = ITEM(0); assert(r <= 0 || S.item[0].texture); } }
        assert(right(1) && images == 2 && textures == 2 && S.item[0].texture != S.item[CUSTOM].texture && !memcmp((void *)AT(S.item[0].texture, 0x18, u64), bag, 65536) && AT(S.item[0].texture, 0x46, u16) == 2); if (!stops) assert(r == 1);
    }
    /* one that fails is no trouble for the other */
    for (int bad = 1; bad < 3; bad++) for (int first = 0; first < 2; first++) {
        game(); if (bad == 1) no_image = 1; else no_texture = 1;
        pic_code(); if (first) looks(1);
        for (i = 0; i < 40; i++) { drawn(); int r = ITEM(1); assert(first ? r >= 0 : r <= 0); look(); } assert(ITEM(1) == (first ? 1 : -1));
        if (first) assert(line(0) && g_cu == -1 && SAYS("made no texture") && checked[0] == '0' && !S.custom); else assert(right(1));
    }
    /* the last Leonida went while the game was at it: waited for, and an item's half made one is made anew */
    game(); pic_code(); S.req = 2; S.which = 0; looks(5); assert(!S.item[CUSTOM].image && S.which == 0); S.done = 1; looks(ALL); assert(right(1));
    game(); pic_code(); S.req = 4; S.which = 0; S.done = 1; looks(5); assert(S.which == 0); S.done = 3; looks(ALL); assert(right(1)); game(); pic_code(); S.req = 2; S.done = 4; looks(ALL); assert(right(1));
    /* the code is not in: an empty line, told once */
    game(); live = -1; looks(ALL); assert(line(0) && g_cu == -1 && SAYS("another mod") && checked[0] == '0' && writes == 1 && !S.req && pic_code() && pic_code() == g_pic.not);
    game(); looks(ALL); next_leonida(); looks(ALL); assert(right(1) && strstr(logged, "code is still in") && !strstr(strstr(logged, "code is still in") + 1, "code is"));   /* told once */
    /* our texture is gone, as the game's side tells: an empty line, for good. As read from here: nothing changes, but no cover is written into it */
    for (i = 0; i < 4; i++) {
        game(); looks(ALL); logged[0] = 0; other_texture = i == 3; if (!i) S.item[CUSTOM].refused = 1; else if (i == 1) AT((u64)image[0], 0x10, u64) = 0; else if (i == 2) AT((u64)gpu[0], 0x46, u16) = 1;
        if (i) { g_fold = 2; ip_folder_changed(); assert(pixels[0][0] == cover[1][0]); }
        if (i) { looks(8); assert(line(OURS) && g_cu == 1 && writes == 2); other_texture = 0; continue; }
        looks(8); assert(line(0) && g_cu == -1 && SAYS("GONE") && checked[0] == '0' && writes == 3); memcpy(table, all, sizeof table); looks(8); assert(line(all[AT_CUSTOM].key));
    }
    /* our state reads as nothing for a moment */
    game(); looks(ALL); static struct state kept; kept = S; memset(&S, 0, sizeof S); looks(8); assert(!S.req && writes == 2); S = kept; looks(4); assert(right(1) && images == 1);
    /* the game closes while the code goes in: nothing is told or written, and the next game is a new one */
    game(); gone_at_write = 1; look(); assert(gone && !writes && !g_cu && !strstr(logged, "could not")); game(); looks(ALL); assert(right(1));
    game(); pic_code(); memcpy(&s, &S, sizeof s); write_fails = 1; closes = 1; assert(!pic_make(&s, 0, "bag", bag) && gone && !g_pic.failed);
    /* a write that fails is tried again: the station's key, ours, the line */
    for (i = 1; i < 4; i++) { game(); looks(3); assert(S.item[CUSTOM].texture && !S.custom && line(0)); write_fails = i; look(); assert(!write_fails && line(0) && !g_cu); look(); assert(right(1) && writes == 2); }
    game(); write_fails = 6; look(); assert(!write_fails && line(all[AT_CUSTOM].key) && !g_cu); looks(ALL); assert(right(1));
    puts("ok");
}
