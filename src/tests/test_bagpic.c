/* bagpic/bagpic.c and bagpic.h: the baggie's picture. The game's functions and the radio's helpers are stand-ins. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#define VALUE_VT value_vt
#define SIZES sizes
#include "../bagpic/bagpic.c"
struct state S; u32 UI_FLAGS; u8 value_vt[8], sizes[0x38 * 8];
#define BAGGIE 0x1122334455667788ull
#define CIGS   0x8877665544332211ull
#define WIDE   0x7000000000000001ull
static u32 rows[3] = { 1, 2, 0 }, images, textures; static u8 manager[0x50], image[0x40], ui[0x70], gpu[0x50]; static int no_image;
u8 *file_of(u64 key) { key &= ~0x7FF000ull; return key == (CIGS & ~0x7FF000ull) ? (u8 *)&rows[0] : key == (WIDE & ~0x7FF000ull) ? (u8 *)&rows[1] : 0; }
u64 make_image(u64 a, u64 b, u64 *size, u64 c, u64 d, u64 e) { assert(a == 1 && b == 1 && *size == 0x8000000080ull && !c && !d && !e); images++; return no_image ? 0 : (u64)image; }
u64 make_texture(u64 i, u64 m) { assert(i == (u64)image && m == (u64)manager && !AT(m, 0x48, u64)); textures++; return (u64)ui; }

#define BAGPIC_LEARN
static pid_t g_pid = 1; static uint64_t g_base; static int g_own = 1; static char logged[8192], checked[256]; static int live, filled, bad_texture, write_fails;
static const unsigned char BAGPIC_RGBA[65536] = { 7 };
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void lg(const char *f, ...) { va_list v; va_start(v, f); size_t n = strlen(logged); vsnprintf(logged + n, sizeof logged - n, f, v); va_end(v); strcat(logged, "\n"); }
#define lg_step lg
static void check_ran(const char *w, uint32_t n) { (void)w; (void)n; }
static void check_value(const char *w, int ok, const char *f, ...) { va_list v; int n = sprintf(checked, "%s %d ", w, ok); va_start(v, f); vsnprintf(checked + n, sizeof checked - n, f, v); va_end(v); }
static int phys_rw(uint64_t a, void *p, size_t n, int w) {
    u8 *at = (u8 *)&S + (a - g_base - 0xE81A000u); assert(a >= g_base + 0xE81A000u && at + n <= (u8 *)(&S + 1));
    if (w && write_fails) return -1;
    memcpy(w ? (void *)at : p, w ? p : (void *)at, n); return 0;
}
static int rc_rd(uint64_t a, void *p, size_t n) { memcpy(p, (void *)a, n); return 0; }
static int rc_wr(uint64_t a, const void *p, size_t n) { memcpy((void *)a, p, n); return 0; }
#define N_LINES(g) (sizeof g / sizeof g[0])
#define live_state(g, n) ((void)(g), live)
#define live_write(g, n, on) ((void)(g), live = 1, 0)
static uint64_t the_manager;
static uint64_t ic_tm(void) { return the_manager; }
static int ic_fill_with(const char *who, uint64_t i, const uint8_t *px) { assert(strstr(who, "Baggie") && i == (u64)image && px == BAGPIC_RGBA && !textures); filled++; return 0; }
static uint64_t ic_check_tex_of(const char *who, uint64_t i, uint64_t t) { (void)who; return i == (u64)image && t == (u64)ui && !bad_texture ? (u64)gpu : 0; }
#include "../bagpic.h"

static u8 element[0x200], value[2][0x28], other[0x28]; static u8 *items[3]; static struct { u8 **p; u16 n; } list;
static void game(void) {                                         /* a new start of the game */
    memset(&S, 0, sizeof S); memset(element, 0, sizeof element); memset(value, 0, sizeof value); memset(other, 0, sizeof other); g_pid++; live = 0; images = textures = 0;
    filled = no_image = bad_texture = write_fails = 0; logged[0] = checked[0] = 0; the_manager = (u64)manager; memset(manager, 0, sizeof manager); memset(image, 0, sizeof image); AT(image, 8, u32) = 1; AT(gpu, 0x46, u16) = 1;
    AT(sizes + 0x38, 8, u32) = 256 << 16 | 256; AT(sizes + 0x70, 8, u32) = 64 << 16 | 256; UI_FLAGS = 0; remove("/data/leonida-ee/bagpic.txt");
    items[0] = other; items[1] = value[0]; items[2] = 0; list.p = items; list.n = 3; AT(element, 0x88, void *) = &list;
    AT(value[0], 0, u8 *) = value_vt; AT(other, 0, u8 *) = sizes; AT(other, 0x18, u64) = BAGGIE;
}
#define KEY AT(value[0], 0x18, u64)
#define OWN AT(element, 0x198, u64)
static void draw(int n) { while (n--) look(element); }
static void second(void) { draw(3); bagpic_tick(); }

int main(void) {
    /* the whole way: picture made, keys found in the open wheel, then put in */
    game();
    KEY = BAGGIE; second(); assert(S.req == 1 && !images && S.learn); second(); assert(images == 1 && filled == 1 && S.req == 3 && AT(image, 8, u32) == 2);
    AT(manager, 0x48, u64) = 5; second(); assert(!textures && S.req == 3); AT(manager, 0x48, u64) = 0;   /* another thread makes textures now: not asked */
    second(); assert(textures == 1 && S.texture == (u64)gpu && AT(gpu, 0x46, u16) == 2);
    assert(!S.seen && KEY == BAGGIE && !S.missing);              /* no wheel open: nothing noted, nothing changed */
    UI_FLAGS = 4; KEY = WIDE; second(); KEY = BAGGIE; second(); assert(S.seen == 2 && KEY == BAGGIE && !S.missing && strstr(logged, "NOT IN THIS COPY"));   /* no stand-in yet: a wide one is none */
    OWN = CIGS; second(); assert(S.missing == BAGGIE && S.instead == (CIGS ^ 0x1000) && strstr(logged, "is ready"));
    draw(1); assert(KEY == (CIGS ^ 0x1000) && OWN == CIGS && S.swaps == 1 && AT(other, 0x18, u64) == BAGGIE);
    draw(5); assert(S.swaps == 1); KEY = BAGGIE; draw(1); assert(S.swaps == 2 && KEY == (CIGS ^ 0x1000));     /* the game puts its own back */
    KEY = 0; draw(1); assert(!KEY); KEY = WIDE; draw(1); assert(KEY == WIDE); OWN = BAGGIE; draw(1); assert(OWN == (CIGS ^ 0x1000));
    bagpic_tick(); assert(strstr(checked, "picture 1 step 3")); S.refused = 1; bagpic_tick(); assert(strstr(checked, "picture 0 "));
    assert(images == 1 && textures == 1);
    /* a dictionary entry is noted too, and every one once */
    game(); UI_FLAGS = 4; AT(value[0], 8, u64) = 77; AT(value[0], 0x10, u32) = 99; draw(9); assert(S.seen == 0); S.learn = 1; draw(9); assert(S.seen == 1 && S.at[0].file == 77 && S.at[0].name == 99 && S.at[0].known == 3 && S.at[0].times == 9); AT(value[0], 0x10, u32) = 98; draw(1); assert(S.seen == 2 && S.at[1].name == 98);
    for (u64 k = 1; k < 200; k++) { KEY = k; draw(1); } assert(S.seen <= SEEN);
    /* another Leonida in the same game goes on where the last one was */
    for (int stop = 1; stop < 5; stop++) { game(); for (int i = 0; i < stop; i++) second(); memset(&g_bp, 0, sizeof g_bp); for (int i = 0; i < 6; i++) second(); assert(images == 1 && textures == 1 && S.texture && g_bp.step == 3 && AT(gpu, 0x46, u16) == 2); }
    /* things that go wrong leave the empty tile as it is */
    game(); no_image = 1; KEY = BAGGIE; for (int i = 0; i < 6; i++) second(); assert(g_bp.in < 0 && KEY == BAGGIE && !S.instead && !textures);
    game(); bad_texture = 1; for (int i = 0; i < 6; i++) second(); assert(g_bp.in < 0 && !S.texture && !S.instead);
    game(); the_manager = 0; for (int i = 0; i < 6; i++) second(); assert(!images && !g_bp.step && g_bp.in == 1); the_manager = (u64)manager; for (int i = 0; i < 4; i++) second(); assert(g_bp.step == 3);
    game(); live = -1; second(); assert(g_bp.in < 0 && !S.req && strstr(logged, "another mod"));
    game(); g_own = 0; second(); assert(!g_bp.in && !live); g_own = 1;
    game(); S.missing = BAGGIE; S.instead = 0x5000ull; KEY = BAGGIE; draw(1); assert(KEY == BAGGIE);   /* the stand-in is not in this copy */
    AT(element, 0x88, void *) = 0; draw(1); list.n = 0; AT(element, 0x88, void *) = &list; draw(1);
    puts("ok");
}
