/* needs: gRA */
/* Run Anywhere: the real cave and its four calls (the bytes in game/<version>/) with every kind of area, and what the payload says about it.
   The two functions of the game behind it are small ones here. x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop

static uint64_t g_base;
static uint8_t *at(uint64_t rva) { return (uint8_t *)(uintptr_t)(g_base + rva); }
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); at(l->rva)[i] = (uint8_t)v; } }

/* ------------------------------------------------ vipatch.c, live_code.h and log_check.h on this block */
static int g_own = 1, g_on[1]; static long g_play_s;
static char text[192]; static int verdict;
static int phys_rw(uint64_t a, void *b, size_t n, int w) { assert(!w); memcpy(b, (void *)(uintptr_t)a, n); return 0; }
static int cfg_index(const char *k) { assert(!strcmp(k, "Run anywhere")); return 0; }
static uint32_t leads_to(uint32_t site) { int32_t d; assert(at(site)[0] == 0xE8); memcpy(&d, at(site + 1), 4); return site + 5 + (uint32_t)d; }
static int live_get(const char *n) { cfg_index(n); return leads_to(RA_NAME) == gRA[0].rva; }
static int live_set(const char *n, int on) {
    cfg_index(n);
    if (on) line(&gRA[0], gRA[0].new_);
    for (int i = 1; i < 5; i++) line(&gRA[i], on ? gRA[i].new_ : gRA[i].orig);
    return 0;
}
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_none(const char *n) { cfg_index(n); text[0] = 0; verdict = -1; }
static void check_value(const char *n, int ok, const char *f, ...) { cfg_index(n); verdict = ok; va_list a; va_start(a, f); vsnprintf(text, sizeof text, f, a); va_end(a); }
#include "run_anywhere.h"
#define BOX (*(struct ra_box *)at(RA_BOX))

/* ---- the game: a person's number -> the blackboard; the name of the area in it */
#define PLAYER 0x60001u
#define OTHER  0x60002u
static uint8_t board[0x80]; static int has_board, has_name, asked, crooked; static uint32_t area;
static void *game_board(uint32_t who) { assert(who == PLAYER || who == OTHER); return has_board ? board : NULL; }
__attribute__((visibility("hidden"), used)) int game_read(void *b, uint64_t key, uint32_t *to, uint64_t sp) {
    crooked |= (sp & 15) != 8; asked++;
    assert(b == board + 0x40 && key == 0xEACEA4DEu && !*to);
    if (has_name) *to = area;
    return has_name;
}
static void jump(uint32_t from, void *to) { uint8_t *p = at(from); p[0] = 0x49; p[1] = 0xBB; memcpy(p + 2, &to, 8); p[10] = 0x41; p[11] = 0xFF; p[12] = 0xE3; }   /* mov r11, to; jmp r11 */

/* one of the four calls, as the game comes to it: aligned stack; what has to survive a call does */
__attribute__((visibility("hidden"))) uint64_t g_site, g_who, g_answer, g_same;
#ifdef __APPLE__
#define C(x) "_" #x
#else
#define C(x) #x
#endif
__asm__(".text\n.globl " C(run_site) "\n" C(run_site) ":\n"
        "push %rbx; push %rbp; push %r12; push %r13; push %r14; push %r15; sub $8,%rsp\n"
        "mov $0x1b,%ebx; mov $0x1c,%r12d; mov $0x1d,%r13d; mov $0x1e,%r14d; mov $0x1f,%r15d; mov %rsp,%rbp; mov " C(g_who) "(%rip),%rdi\n"
        "jmp *" C(g_site) "(%rip)\n"
        ".globl " C(run_back) "\n" C(run_back) ": mov %rax," C(g_answer) "(%rip)\n"
        "sub %rsp,%rbp; lea (%rbp,%rbx),%rax; add %r12,%rax; add %r13,%rax; add %r14,%rax; add %r15,%rax; mov %rax," C(g_same) "(%rip)\n"
        "add $8,%rsp; pop %r15; pop %r14; pop %r13; pop %r12; pop %rbp; pop %rbx; ret\n"
        ".globl " C(read_entry) "\n" C(read_entry) ": mov %rsp,%rcx; jmp " C(game_read) "\n");
extern void run_site(void), run_back(void), read_entry(void);

static const uint32_t SITES[4] = { RA_CURVE, RA_NAME, RA_RECORD, RA_MOVER };
static int board_for(uint32_t who) {                    /* does the game get a blackboard: the same answer at all four */
    int got = -1;
    for (int i = 0; i < 4; i++) {
        g_site = g_base + SITES[i]; g_who = who; g_answer = 1;
        run_site();
        assert(g_same == 0x1B + 0x1C + 0x1D + 0x1E + 0x1F && (!g_answer || g_answer == (uint64_t)(uintptr_t)board));
        assert(got < 0 || got == (g_answer != 0)); got = g_answer != 0;
    }
    return got;
}

int main(void) {
    static const uint32_t SLOW[] = { 0xDBE4BF79, 0xE2906FC5, 0x216993EA, 0xE9091537, 0x7748019A, 0x823AAD82 }, NOT[] = { 0xE4DF46D5, 0xC44A908A, 0, 1, 0xFFFFFFFF };
    uint8_t *m = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(m != MAP_FAILED);
    g_base = (uint64_t)(uintptr_t)m;
    memset(at(gRA[0].rva - 0x100), 0xCC, 0x200);               /* a jump beside the code stops there */
    BOX = (struct ra_box){ 0, 0 };
    jump(RA_BOARD, (void *)(uintptr_t)game_board); jump(RA_READ, (void *)(uintptr_t)read_entry);
    for (int i = 0; i < 4; i++) jump(SITES[i] + 5, (void *)(uintptr_t)run_back);
    static uint8_t player[0xA0]; uint64_t p = (uint64_t)(uintptr_t)player; uint32_t who = PLAYER;
    memcpy(player + 0x9C, &who, 4); memcpy(at(PLAYER_PED), &p, 8);
    for (int i = 0; i < 4; i++) { assert(gRA[i + 1].rva == SITES[i]); line(&gRA[i + 1], gRA[i + 1].orig); assert(leads_to(SITES[i]) == RA_BOARD); }

    has_board = has_name = 1; area = SLOW[0];
    assert(rar_get() == 0 && board_for(PLAYER) && !asked);      /* off: the game's own */
    g_play_s = 1; ra_tick(); assert(!text[0]);
    rar_set(1); g_on[0] = 1; assert(rar_get() == 1);
    ra_tick(); assert(verdict == CHECK_WAITS);
    for (unsigned i = 0; i < sizeof SLOW / 4; i++) {
        area = SLOW[i]; uint32_t before = BOX.held;
        assert(!board_for(PLAYER) && BOX.held == before + 4 && BOX.last == area);
        assert(board_for(OTHER) && BOX.held == before + 4);     /* everybody else walks there as ever */
    }
    uint32_t held = BOX.held;
    for (unsigned i = 0; i < sizeof NOT / 4; i++) { area = NOT[i]; assert(board_for(PLAYER) && BOX.held == held); }
    area = SLOW[0];
    has_name = 0; assert(board_for(PLAYER)); has_name = 1;
    has_board = 0; asked = 0; assert(!board_for(PLAYER) && !asked); has_board = 1;
    p = 0; memcpy(at(PLAYER_PED), &p, 8); assert(board_for(PLAYER));    /* no player while the game loads */
    p = (uint64_t)(uintptr_t)player; memcpy(at(PLAYER_PED), &p, 8);
    assert(BOX.held == held && !crooked);
    ra_tick(); assert(verdict == CHECK_OK && !strcmp(text, "a walk-only area held back 24 times, the last one 823aad82"));
    rar_set(0); assert(board_for(PLAYER)); ra_tick(); assert(verdict == -1);
    puts("Run Anywhere: four calls, six areas, only the player");
    return 0;
}
