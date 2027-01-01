/* needs: HAS_RADIO */
/* The pictures beside rows in Settings, both sides: rowpic.h with own_pic.h and ui_image.h as they are, and the code in the game as it is written into it
   (gRP, gBP, the tab's lines). The game's own functions that this code calls, and its menu, are played here: the menu asks a row for the name of its
   picture, then for the size by that name until it is told one, then for the texture. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <unistd.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
#include "tab_base.h"
#include "data_radio.h"
static uint8_t *g_mem; static uint64_t g_base; static pid_t g_pid = 100;
static void *at(uint32_t rva) { return g_mem + rva; }
static int64_t the_time; static int64_t now_ms(void) { return the_time; }
static char g_log[1 << 16], g_check[256]; static int g_ok, steps, told_at;      /* told_at: the step before the first line since it was 0 */
static void lg(const char *f, ...) { if (!told_at) told_at = steps; va_list ap; va_start(ap, f); size_t n = strlen(g_log); vsnprintf(g_log + n, sizeof g_log - n, f, ap); va_end(ap); strcat(g_log, "\n"); assert(strlen(g_log) < sizeof g_log - 2000); }
#define lg_step lg
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *n, int ok, const char *f, ...) { assert(!strcmp(n, "Pictures in Settings")); va_list ap; va_start(ap, f); vsnprintf(g_check, sizeof g_check, f, ap); va_end(ap); g_ok = ok; }

/* the payload's way into the game: counted, may fail, and the game may close at any of them. After that not one more is allowed */
static int g_own = 1, g_tab_ready = 1, g_only_tab, gone, closes, fails;
static int quiet; static size_t late[2], most_late[2];  /* quiet: it closes behind this step, which nobody sees until they ask: the bytes read and written after that */
static int own_gone(pid_t p) { (void)p; return gone; }
static int way(size_t n, int w) {
    if (quiet && gone) { late[w] += n; if (late[w] > most_late[w]) most_late[w] = late[w]; return 0; }
    assert(!gone); steps++; if (closes && !--closes) { gone = 1; return -1; } if (quiet && steps == quiet) gone = 1; return fails && !--fails ? -1 : 0;
}
static uint64_t locked;                            /* pixels at this place are not taken */
static int phys_rw(uint64_t a, void *b, size_t n, int w) { if (way(n, w) || (w && locked && a >= locked && a < locked + (1 << 20))) return -1; if (w) memcpy((void *)(uintptr_t)a, b, n); else memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int rc_rd(uint64_t a, void *b, size_t n) { return phys_rw(a, b, n, 0); }
static int rc_wr(uint64_t a, const void *b, size_t n) { return phys_rw(a, (void *)(uintptr_t)b, n, 1); }
static int taken;                                  /* another mod's code is at the site of this group's first call */
static const void *whose;
static int live_state(const struct pline *l, int n) {
    if (taken && l == whose) return -1;
    static uint8_t b[2048]; int on = 0;
    for (int i = 0; i < n; i++) { hexb(l[i].new_, b, sizeof b); on += !memcmp(at(l[i].rva), b, l[i].n); }
    return on == n;
}
static int no_write;
static int live_write(const struct pline *l, int n, int on) {
    static uint8_t b[2048]; (void)on; if (no_write || way(0, 1)) return -1;
    for (int i = 0; i < n; i++) { hexb(l[i].new_, b, sizeof b); memcpy(at(l[i].rva), b, l[i].n); }
    return 0;
}
#define RADIO_DIR "/nowhere"
#include "ui_image.h"
#include "own_pic.h"
#pragma GCC diagnostic pop
#include "rowpic.h"

/* a setting's picture: rows and settings all differ, setting 4 of the last row has none */
static int decoded, closes_meanwhile;
static uint32_t dot(uint32_t row, uint32_t setting, uint32_t k) { return (row * 1000003u + setting * 7919u + k) * 2654435761u | 0xFF000000u; }
int row_pic(uint32_t row, uint32_t setting, uint8_t *rgba) {
    decoded++; if (closes_meanwhile && !--closes_meanwhile) gone = 1;
    if (row >= RP_N || setting > 18 || (row == RP_N - 1 && setting == 4)) return 0;
    for (uint32_t k = 0; k < RP_W * RP_H; k++) { uint32_t v = dot(row, setting, k); memcpy(rgba + 4 * k, &v, 4); }
    return 1;
}

/* the game's side */
#define SYSV __attribute__((noinline, used))
enum { MADE = 16 };
static struct plane { uint32_t w, h; uint64_t pitch, size; uint8_t *data; } planes[MADE];
static struct image { uint64_t vt, refs, tex, a[4]; struct plane *plane; } images[MADE];
static struct gpu { uint8_t a[0x18]; uint8_t *mem; uint8_t b[0x18]; uint16_t w, h; uint8_t c[10]; uint16_t owners; uint8_t d[8]; } gpus[MADE];
static struct ui { uint64_t vt; uint8_t a[0x58]; struct gpu **gpu; struct gpu *it; } uis[MADE];
_Static_assert(offsetof(struct image, plane) == 0x38 && offsetof(struct gpu, w) == 0x38 && offsetof(struct gpu, owners) == 0x46 && offsetof(struct ui, gpu) == 0x60, "as the game has them");
static int nimages, ntextures, no_image, no_texture, odd_memory; static uint64_t tm[16]; static uint8_t hal[0xA000];
SYSV static uint64_t game_image(uint64_t format, uint64_t mips, uint32_t *size, uint64_t use, uint64_t heap, uint64_t x) {
    assert(format == 1 && mips == 1 && !use && !heap && !x && nimages < MADE); if (no_image) return 0;
    struct plane *p = &planes[nimages]; struct image *im = &images[nimages++]; memset(im, 0, sizeof *im);
    *p = (struct plane){ size[0], size[1], size[0] * 4u, size[0] * 4ull * size[1], NULL }; p->data = malloc(p->size); assert(p->data); im->refs = 1; im->plane = p; return (uint64_t)(uintptr_t)im;
}
SYSV static uint64_t game_texture(struct image *im, uint64_t m) {
    assert(m == (uint64_t)(uintptr_t)tm && !im->tex && ntextures < MADE); if (no_texture) return 0;
    struct gpu *g = &gpus[ntextures]; struct ui *u = &uis[ntextures++]; memset(g, 0, sizeof *g); memset(u, 0, sizeof *u);
    g->mem = aligned_alloc(4096, 1 << 20); assert(g->mem); memcpy(g->mem, im->plane->data, im->plane->size); if (odd_memory) memmove(g->mem + 64, g->mem + 2048, 2048);
    g->w = (uint16_t)im->plane->w; g->h = (uint16_t)im->plane->h; g->owners = 1; u->vt = g_base + RI_TEX_VT; u->it = g; u->gpu = &u->it; im->tex = (uint64_t)(uintptr_t)u; return im->tex;
}
SYSV static void game_draw_first(void) { }
static int size_calls, texture_calls, wraps; static uint64_t last_name; static struct gpu *wrapped;
SYSV static uint64_t game_size(uint64_t out, uint64_t dict, uint32_t name, uint8_t *known, uint8_t *loaded) { (void)out; assert(dict == 0x77); size_calls++; last_name = name; *known = *loaded = 1; return 0; }
SYSV static uint64_t game_find(uint64_t ui, uint32_t one, uint64_t dict, uint32_t name) { assert(ui == 0x55 && one == 1 && dict == 0x77); texture_calls++; last_name = name; return 0x1234; }
typedef double part __attribute__((vector_size(16)));
SYSV static uint64_t game_wrap(uint64_t ui, struct gpu *g, uint32_t name, uint32_t one, uint32_t slot, uint64_t key, part a, part b) {
    assert(ui == 0x55 && !name && one == 1 && slot == 0x3FFFFF && !key && a[0] == 3 && a[1] == 4 && b[0] == 4 && b[1] == 3 && g->owners >= 2); wraps++; g->owners++; wrapped = g; return 0x4321;
}
static void put_jump(uint32_t rva, void *f) { uint8_t c[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; uint64_t v = (uint64_t)(uintptr_t)f; memcpy(c + 2, &v, 8); memcpy(at(rva), c, sizeof c); }
static void *to(uint32_t site) { int32_t r; assert(*(uint8_t *)at(site) == 0xE8); memcpy(&r, (uint8_t *)at(site) + 1, 4); return at(site + 5 + (uint32_t)r); }
#define SIZE_SITE (gRP[1].rva)
#define REGION_SITE (gRP[2].rva)
#define TEXTURE_SITE (gRP[3].rva)
/* the menu asks for a size: its answer as the game reads it, 4 = there it is, 1 = loading, 3 = there is none. The second place that asks wants the pixels */
static int ask_size(uint32_t name) {
    float size[2] = { -1, -1 }, px[2] = { -1, -1 }; uint8_t known = 7, loaded = 7, a = 7, b = 7;
    typedef void (*asks)(float *, uint64_t, uint32_t, uint8_t *, uint8_t *);
    ((asks)to(SIZE_SITE))(size, 0x77, name, &known, &loaded); ((asks)to(REGION_SITE))(px, 0x77, name, &a, &b); assert(a == known && b == loaded && (px[0] > 0) == (size[0] > 0));
    if (size[0] > 0) { assert(size[0] == 1024 && size[1] == 576 && px[0] == RP_W && px[1] == RP_H); return 4; }
    return known ? 2 * loaded + 1 : 3;
}
static uint64_t ask_texture(uint32_t name) { return ((uint64_t (*)(uint64_t, uint32_t, uint64_t, uint32_t, part))to(TEXTURE_SITE))(0x55, 1, 0x77, name, (part){ 3, 4 }); }

/* our rows in the menu */
enum { FIELD = 0x600 };
static uint64_t *row_objects[RP_N];                /* the record's object of each row with a picture */
static uint32_t name_of(int i) {                   /* what the row answers when its page is opened; 0 = no picture */
    uint64_t *o = row_objects[i]; int (*has)(void *, uint32_t) = (int (*)(void *, uint32_t))(uintptr_t)((uint64_t *)(uintptr_t)o[0])[0];
    uint32_t *(*get)(void *, uint32_t) = (uint32_t *(*)(void *, uint32_t))(uintptr_t)((uint64_t *)(uintptr_t)o[0])[1], *p = get(o, FIELD);
    assert((has(o, FIELD) & 0xFF) == (p != NULL)); return p ? *p : 0;
}
static struct { uint32_t name; int drawn; struct gpu *g; } menu[RP_N];
static void open_page(void) { for (int i = 0; i < RP_N; i++) { if (menu[i].g) menu[i].g->owners--; memset(&menu[i], 0, sizeof menu[i]); menu[i].name = name_of(i); } }
static void frame(void) {                          /* a picture is drawn; then each row that is looked at */
    ((void (*)(uint64_t, uint64_t, uint64_t))to(gBP[N_LINES(gBP) - 3].rva))(1, 2, 3);
    for (int i = 0; i < RP_N; i++) {
        if (!menu[i].name || menu[i].drawn) continue;
        int r = ask_size(menu[i].name); if (r == 1) continue;
        menu[i].drawn = 1; if (r == 4 && ask_texture(menu[i].name)) menu[i].g = wrapped;
    }
}
static void second(int looks) { while (looks-- && !gone) { frame(); the_time += 50; rowpic_tick(); } }
static void set(int i, uint32_t v) { memcpy(at(RP_ROWS[i].val), &v, 4); }
static int shows(int i, uint32_t v) { if (!menu[i].g) return 0; for (uint32_t k = 0; k < RP_W * RP_H; k++) { uint32_t p; memcpy(&p, menu[i].g->mem + 4 * k, 4); if (p != (v == ~0u ? 0 : dot((uint32_t)i, v, k))) return 0; } return 1; }
#define STATE ((struct bp_state *)at(BP_S))
#define SAYS(t) (strstr(g_log, t) != NULL)
static void next_leonida(void) { memset(&g_pic, 0, sizeof g_pic); memset(&g_rp, 0, sizeof g_rp); }
static void new_game(void) {
    static uint8_t b[2048];
    for (int i = 0; i < nimages; i++) free(planes[i].data);
    for (int i = 0; i < ntextures; i++) free(gpus[i].mem);
    g_pid++; next_leonida(); gone = closes = closes_meanwhile = quiet = fails = locked = taken = no_write = no_image = no_texture = odd_memory = nimages = ntextures = decoded = size_calls = texture_calls = wraps = 0; g_own = g_tab_ready = 1; g_only_tab = 0;
    memset(menu, 0, sizeof menu); memset(at(BP_S), 0, sizeof(struct bp_state)); g_log[0] = g_check[0] = 0;
    for (int i = 0; i < (int)N_LINES(gRP); i++) { hexb(gRP[i].orig, b, sizeof b); memcpy(at(gRP[i].rva), b, gRP[i].n); }
    for (int i = 0; i < (int)N_LINES(gBP); i++) { hexb(gBP[i].orig, b, sizeof b); memcpy(at(gBP[i].rva), b, gBP[i].n); }
    for (int i = 0; i < RP_N; i++) set(i, 0);
}
/* the game's own bytes at a site lead to the game's function, so the menu works without us too */
static void no_pictures(void) { for (int i = 0; i < RP_N; i++) assert(!menu[i].g); open_page(); for (int i = 0; i < RP_N; i++) assert(!menu[i].name); second(5); assert(!wraps || gone); }

int main(void) {
    g_mem = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(g_mem != MAP_FAILED); g_base = (uint64_t)(uintptr_t)g_mem;
    static uint8_t b[2048];
    for (size_t i = 0; i < N_LINES(g_names); i++) { line_new(g_base, &g_names[i], b, sizeof b); memcpy(at(g_names[i].rva), b, g_names[i].n); }
    for (uint32_t i = 0; i < 16; i++) { uint32_t v = 0x500 + i; memcpy(*(void **)((uint8_t *)at(0xE806090) + 16 * i), &v, 4); }
    const uint32_t field = FIELD; memcpy(at(PIC_FIELD), &field, 4);
    put_jump(RI_IMAGE_CREATE, game_image); put_jump(RI_IMAGE_TEXTURE, game_texture); put_jump(BP_DRAW_FIRST, game_draw_first); put_jump(BP_WRAP, game_wrap); put_jump(PIC_SIZE_WAS, game_size); put_jump(PIC_TEXTURE_WAS, game_find);
    uint64_t v = (uint64_t)(uintptr_t)hal; memcpy(at(RI_HAL_A), &v, 8); v = (uint64_t)(uintptr_t)tm; memcpy(hal + 0x9E80, &v, 8); tm[0] = g_base + RI_TM_VT;

    /* the rows: those of RP_ROWS have a class of their own, in the same order, and answer the picture field with a name of their own. All others as ever */
    int rows = 0, found = 0;
    for (int i = 0; i < RP_N; i++) STATE->item[PIC_ROWS + i].on = RP_LOADS;
    for (uint64_t *o; (o = *(uint64_t **)at(TAB_ROW_LIST + 8 * (uint32_t)rows)); rows++) {
        uint64_t *obj = o + 11, *cls = (uint64_t *)(uintptr_t)obj[0]; int mine = -1;
        for (int i = 0; i < RP_N; i++) if (o[2] == g_base + RP_ROWS[i].val) mine = i;
        void *(*get)(void *, uint32_t) = (void *(*)(void *, uint32_t))(uintptr_t)cls[1]; uint32_t *p = get(obj, FIELD);
        assert(!!p == (mine >= 0) && cls[2] == *(uint64_t *)at(0xE806080)); if (p) { assert(*p == 0x4C454F00u + (uint32_t)mine); row_objects[mine] = obj; found++; }
        for (uint32_t i = 0; i < 16; i++) assert(get(obj, 0x500 + i) == (uint8_t *)(uintptr_t)obj[1] + *(uint64_t *)at(0xE806098 + 16 * i));
        assert(!get(obj, 0x7777) && !(((int (*)(void *, uint32_t))(uintptr_t)cls[0])(obj, 0x7777) & 0xFF));
    }
    assert(rows > 60 && found == RP_N);

    /* before our code is in, or without it, the rows have no picture. The names of the game's pictures always go their old way, with all they have */
    new_game(); no_pictures(); assert(!STATE->item[PIC_ROWS].asked); new_game(); second(1); assert(SAYS("their code is in") && !decoded && !nimages);
    static const uint32_t names[] = { 0, 1, 0x55C08C6E, 0x4C454EFF, 0x4C454F08, ~0u };
    for (int i = 0; i < 6; i++) { int s = size_calls, t = texture_calls; assert(ask_size(names[i]) == 3 && size_calls == s + 2 && last_name == names[i]); assert(ask_texture(names[i]) == 0x1234 && texture_calls == t + 1 && last_name == names[i]); }
    for (uint32_t n = 0x4C454F00 + RP_N; n < 0x4C454F08; n++) assert(ask_size(n) == 3 && !ask_texture(n));   /* ours, but of no row */
    /* Settings never opened: nothing is made, nothing is written */
    the_time += 100000; for (int i = 0; i < 200; i++) rowpic_tick(); assert(!decoded && !nimages && g_ok == CHECK_WAITS && strstr(g_check, "0 of 3 rows"));

    /* Settings opened: loading, then each row has the picture of its setting, one texture each, for the whole game */
    set(0, 6); set(1, 2); open_page(); for (int i = 0; i < RP_N; i++) assert(menu[i].name && ask_size(menu[i].name) == 1 && !ask_texture(menu[i].name));
    second(20); assert(shows(0, 6) && shows(1, 2) && shows(2, 0) && nimages == RP_N && ntextures == RP_N && g_ok == CHECK_OK && strstr(g_check, "3 of 3 rows asked for one, 3 ready, 0 impossible; handed over 3 times, refused 0"));
    /* another setting: at the next look; the same one: not a byte */
    for (uint32_t s = 0; s <= 18; s++) { set(0, s); second(1); assert(shows(0, s) && shows(1, 2) && shows(2, 0)); }
    int d = decoded; steps = 0; second(100); assert(decoded == d && steps == 100 * (1 + RP_N));   /* only looks: at our state and at each row */
    for (int i = 0; i < 50; i++) { open_page(); second(2); assert(shows(0, 18) && menu[0].g->owners == 3); } assert(nimages == RP_N);
    /* a setting without a picture: nothing to see, not the one before; told once */
    set(2, 3); second(1); assert(shows(2, 3)); set(2, 4); second(1); assert(shows(2, ~0u) && SAYS("Lucia's Look has none for 4")); g_log[0] = 0; set(2, 5); second(1); assert(shows(2, 5)); set(2, 4); second(1); assert(shows(2, ~0u) && !g_log[0]);

    /* a safe start, no block of our own, no tab: nothing */
    for (int k = 0; k < 3; k++) { new_game(); g_only_tab = k == 0; g_own = k != 1; g_tab_ready = k != 2; steps = 0; for (int i = 0; i < 9; i++) rowpic_tick(); assert(!steps && !g_log[0]); }
    /* another mod's code in the way, or ours cannot be written: no pictures, told once, the rows as before */
    for (int k = 0; k < 3; k++) { new_game(); whose = k ? (const void *)gRP : (const void *)gBP; taken = k < 2; no_write = k == 2; for (int i = 0; i < 9; i++) rowpic_tick(); no_pictures(); assert(g_ok == CHECK_WRONG && SAYS("none: ") && !strstr(strstr(g_log, "none: ") + 5, "none: ") && !nimages); }
    /* the game makes no image, or no texture, or keeps its pixels otherwise: no picture, told once a row */
    for (int k = 0; k < 3; k++) {
        new_game(); no_image = k == 0; no_texture = k == 1; odd_memory = k == 2; second(1); open_page(); second(400); assert(!wraps && g_ok == CHECK_WRONG && strstr(g_check, "3 impossible") && SAYS("none at Color Filter") && SAYS("none at Lucia's Look"));
        for (int i = 0; i < RP_N; i++) assert(menu[i].drawn && !menu[i].g);
        g_log[0] = 0; d = decoded; no_pictures(); second(200); assert(!g_log[0] && decoded == d);
    }
    /* the game lets go of one of our textures: that row has no picture any more, the others keep theirs */
    for (int k = 0; k < 4; k++) {
        new_game(); second(1); open_page(); second(20); menu[1].g = NULL;
        if (!k) gpus[1].owners = 1; else if (k == 1) images[1].tex = 0; else if (k == 2) images[1].tex = images[0].tex; else STATE->item[PIC_ROWS + 1].texture = 0;
        uint32_t n = menu[1].name; int w = wraps; assert(!ask_texture(n) && wraps == w); if (k == 3) continue; second(2); assert(SAYS("none at Jason's Look: OUR TEXTURE IS GONE") && ask_size(n) == 3 && !name_of(1) && name_of(0));
        set(0, 9); set(1, 1); second(2); assert(shows(0, 9) && g_ok == CHECK_WRONG);
    }
    /* the game moves the pixels: not written into the old place; a wrong look does not end it, a lasting one does */
    new_game(); second(1); open_page(); second(20); uint8_t *old = gpus[0].mem, *moved = aligned_alloc(4096, 1 << 20); memset(moved, 0, 1 << 20); gpus[0].mem = moved; set(0, 3); second(30); assert(!moved[0]); gpus[0].mem = old; second(30); assert(shows(0, 3) && !SAYS("none at"));
    gpus[0].mem = moved; set(0, 5); second(150); assert(!moved[0] && !moved[4096] && SAYS("none at Color Filter")); gpus[0].mem = old; free(moved);

    /* nobody holds our texture any more, and the menu has not asked for it since: not written into. The game closes while a picture is unpacked: the same */
    new_game(); second(1); open_page(); second(20); uint8_t *px = gpus[0].mem; menu[0].g = NULL; gpus[0].owners = 1; set(0, 8); second(1); assert(!memcmp(px, &(uint32_t){ dot(0, 0, 0) }, 4));
    new_game(); second(1); open_page(); second(20); closes_meanwhile = 1; set(0, 8); second(1); assert(gone && !memcmp(gpus[0].mem, &(uint32_t){ dot(0, 0, 0) }, 4));

    /* the next Leonida in the same game, after any number of looks of the last one: the pictures are there, nothing is made twice */
    for (int stop = 0; stop < 24; stop++) for (int half = 0; half < 2; half++) {
        new_game(); second(1); open_page(); set(0, 1); second(stop); if (half) frame(); next_leonida(); set(0, 2); second(24); assert(shows(0, 2) && shows(1, 0) && shows(2, 0) && nimages == RP_N && ntextures == RP_N && g_ok == CHECK_OK);
    }
    /* Custom's cover made at the same time: each gets its own */
    static uint8_t cover[PIC_SIDE * PIC_SIDE * 4]; memset(cover, 77, sizeof cover);
    for (int start = 0; start < 16; start++) {
        new_game(); second(1); open_page(); struct bp_state s; int r = 0;
        for (int i = 0; i < 40; i++) { second(1); if (i >= start && !(i % 3)) { memcpy(&s, STATE, sizeof s); r = pic_make(&s, PIC_CUSTOM, "cover", cover, PIC_SIDE, PIC_SIDE); assert(r >= 0); } }
        struct gpu *g = (struct gpu *)(uintptr_t)STATE->item[PIC_CUSTOM].texture; assert(r == 1 && g->w == PIC_SIDE && !memcmp(g->mem, cover, sizeof cover) && g->owners == 2 && nimages == RP_N + 1);
        for (int i = 0; i < RP_N; i++) assert(shows(i, 0));
    }
    /* any one read or write fails: at worst that row has no picture, never a wrong one. The game closes at any of them: not one more, and nothing is told as a fault */
    new_game(); second(1); open_page(); steps = 0; set(0, 7); second(24); int most = steps; assert(most > 1000);
    for (int n = 1; n < most; n += n < 60 ? 1 : 131) for (int k = 0; k < 2; k++) {
        new_game(); if (k) closes = n; else fails = n; second(1); if (!gone) open_page(); set(0, 7); second(k ? 24 : 160);
        if (k) { assert(gone && !SAYS("none") && !SAYS("GONE")); continue; }
        for (int i = 0; i < RP_N; i++) assert(!menu[i].name || !menu[i].g || shows(i, i ? 0 : 7));
    }
    /* the game closes and every read and write goes on working, as with freed page tables: at most 32 rows more are written, and as many compared */
    for (int n = 1; n < most; n++) { new_game(); late[0] = late[1] = 0; steps = 0; quiet = n; second(1); if (!gone) open_page(); set(0, 7); second(24); assert(gone); }
    assert(most_late[1] <= RP_PIECE && most_late[0] <= 2 * RP_PIECE + 256);
    /* a write ends half way and the setting goes back to the one before: that one is written again */
    for (int n = 1; n < 30; n++) { new_game(); second(1); open_page(); second(20); set(0, 7); fails = n; second(1); fails = 0; set(0, 0); second(30); assert(shows(0, 0)); }
    /* pixels that are not taken: five tries a second apart, then no more, said once; the other rows go on. Taken again before that: all is well, and the tries count anew */
    new_game(); second(1); open_page(); second(20); g_log[0] = 0; d = decoded; locked = (uint64_t)(uintptr_t)gpus[0].mem; set(0, 7); second(400);
    assert(decoded == d + RP_TRIES && SAYS("none at Color Filter: its pixels could not be written") && !strstr(strstr(g_log, "none at") + 5, "none at") && g_ok == CHECK_WRONG && strstr(g_check, "1 impossible") && !name_of(0)); set(1, 3); second(1); assert(shows(1, 3));
    /* it closes meanwhile, up to the last try: that is not told as a fault */
    for (int n = 0, last = 1; n < last; n++) {
        new_game(); second(1); open_page(); second(20); g_log[0] = 0; steps = 0; locked = (uint64_t)(uintptr_t)gpus[0].mem; set(0, 7); closes = n;
        if (n) { second(400); assert(gone && !SAYS("none at")); } else { told_at = 0; second(400); last = told_at; assert(last > 200); }
    }
    new_game(); second(1); open_page(); second(20); g_log[0] = 0; for (uint32_t k = 1; k < 4; k++) { locked = (uint64_t)(uintptr_t)gpus[0].mem; set(0, k); second(70); locked = 0; second(24); assert(shows(0, k)); } assert(!g_log[0] && g_ok == CHECK_OK);
    printf("%d rows have pictures, looked at with %d reads and writes that fail or see the game close\n", RP_N, most);
    return 0;
}
