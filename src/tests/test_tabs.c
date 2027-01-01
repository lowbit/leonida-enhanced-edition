/* needs: g_names */
/* Leonida's tabs as the game's Settings get them: the tab's own code runs as it is written (asm/tab_list.asm, and 1.2.0's code for the rows and
   their fields), with the game's functions it calls played here. Every row has to come out in one of the two tabs, by the game's rule. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
#pragma GCC diagnostic pop
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "tab_base.h"
#pragma GCC diagnostic pop
static uint8_t *g_mem; static uint64_t g_base; static int g_fail;
static int phys_rw(uint64_t va, void *b, size_t n, int w) { if (g_fail) return -1; if (w) memcpy((void *)(uintptr_t)va, b, n); else memcpy(b, (void *)(uintptr_t)va, n); return 0; }
static char g_log[4096], g_check[256]; static int g_ok;
static void lg(const char *f, ...) { va_list ap; va_start(ap, f); size_t n = strlen(g_log); vsnprintf(g_log + n, sizeof g_log - n, f, ap); va_end(ap); strcat(g_log, "\n"); }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static void check_value(const char *name, int ok, const char *f, ...) { va_list ap; va_start(ap, f); vsnprintf(g_check, sizeof g_check, f, ap); va_end(ap); assert(!strcmp(name, "LEONIDA tabs")); g_ok = ok; }
#include "tabs.h"

#define N(a) (int)(sizeof(a) / sizeof((a)[0]))
#define ROW_LIST 0xE805C00u          /* src/port/tabrows.py */
#define LABELS   0xE806400u
#define CONTEXT  0xE80F100u
#define COUNTS   ((struct tab_counts *)at(TAB_COUNTS))
#define SYSV     __attribute__((noinline, used))
static void *at(uint32_t rva) { return g_mem + rva; }
static uint32_t d(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t q(const void *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static const char *label(uint32_t hash) {
    for (uint64_t i = 0, n = q(at(LABELS)); i < n; i++) if (q((uint8_t *)at(LABELS) + 8 + 16 * i) == hash) return *(char **)(*(uint8_t **)((uint8_t *)at(LABELS) + 16 + 16 * i) + 8);
    return NULL;
}

/* the game's side: an object of its tab class, and its list */
struct tab { uint64_t vt, refs, vt2, zero[2]; uint32_t page, id, title, help; uint8_t open, pad[7]; };
_Static_assert(sizeof(struct tab) == 0x40 && offsetof(struct tab, page) == 0x28 && offsetof(struct tab, open) == 0x38, "the game's tab");
struct list { uint8_t a[0x18]; uint32_t room, n; struct tab *t[16]; };
static int memory, made; static struct tab pool[16];
SYSV static void *game_alloc(uint64_t n) { assert(n == 0x40); if (!memory) return NULL; memory--; memset(&pool[made], 0xEE, 0x40); return &pool[made++]; }
SYSV static void game_make(struct tab *t) { assert(!t->refs); }
SYSV static void game_add(struct list *l, struct tab *t) { l->t[l->n++] = t; }
static void put_jump(uint32_t rva, void *f) { uint8_t c[12] = { 0x48, 0xB8, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xE0 }; uint64_t v = (uint64_t)(uintptr_t)f; memcpy(c + 2, &v, 8); memcpy(at(rva), c, sizeof c); }
static uint32_t to(uint32_t site) { int32_t r; assert(*(uint8_t *)at(site) == 0xE8); memcpy(&r, (uint8_t *)at(site) + 1, 4); return site + 5 + (uint32_t)r; }

/* the game's function at the place where it calls us: r13 = the list, [rbp - 0x58] -> the open tab's place; back come rax = [r13] and
   rdi = r13, and the registers it keeps are as they were. The other one: r12 = the menu. */
void go_tabs(void *code, struct list *l, uint32_t *open, uint64_t out[5]);
void go_rows(void *code, uint8_t *menu);
__asm__(".text\n.intel_syntax noprefix\n"
        "go_tabs: push rbp; push rbx; push r12; push r13; push r14; push r15; sub rsp, 0x68; mov r14, rcx; lea rbp, [rsp + 0x60]\n"
        "mov [rbp - 0x58], rdx; mov r13, rsi; mov ebx, 0x1111; mov r12d, 0x2222; mov r15d, 0x3333; call rdi\n"
        "mov [r14], rax; mov [r14 + 8], rdi; mov [r14 + 16], rbx; mov [r14 + 24], r12; mov [r14 + 32], r15\n"
        "add rsp, 0x68; pop r15; pop r14; pop r13; pop r12; pop rbx; pop rbp; ret\n"
        "go_rows: push r12; mov r12, rsi; call rdi; pop r12; ret\n"
        ".att_syntax");
static void open_settings(struct list *l, uint32_t open) {
    uint64_t out[5];
    go_tabs(at(to(TAB_SITE)), l, &open, out);
    assert(out[0] == q(l) && out[1] == (uint64_t)(uintptr_t)l && out[2] == 0x1111 && out[3] == 0x2222 && out[4] == 0x3333);
}
/* rows of a page: the game's filter as in its "add a row": the page number of the open tab against the row's two */
static uint32_t open_page; static int n_seen; static uint32_t seen[160]; static int all_called;
SYSV static void game_all_rows(void) { all_called++; }
SYSV static int game_add_row(uint8_t *ctx, uint64_t *row) {
    assert(ctx == at(CONTEXT) && *(uint32_t *)(ctx + 0x10) == open_page && !row[1]);
    uint64_t *obj = **(uint64_t ***)(row[0] + 8);        /* row -> its object -> what is asked for its fields */
    const uint32_t *(*field)(void *, uint32_t) = *(void **)(*(uint8_t **)obj + 8);
    const uint32_t *page = field(obj, d(at(TAB_FIELD_PAGE)));
    assert(page && field(obj, 0x7777) == NULL);
    if (page[0] == open_page || page[1] == open_page) seen[n_seen++] = d(field(obj, d(at(TAB_FIELD_TITLE))));
    return 0;
}
static void open_tab(uint32_t page) {
    static uint8_t menu[0x300]; memcpy(menu + 0x22C, &page, 4); open_page = page; n_seen = 0;
    go_rows(at(to(TAB_ROWS_SITE)), menu);
}

int main(void) {
    g_mem = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(g_mem != MAP_FAILED); g_base = (uint64_t)(uintptr_t)g_mem;
    static uint8_t b[2048];
    for (int i = 0; i < N(g_names); i++) { assert(line_new(g_base, &g_names[i], b, sizeof b) == (int)g_names[i].n); memcpy(at(g_names[i].rva), b, g_names[i].n); }
    put_jump(TAB_ALLOC, game_alloc); put_jump(TAB_MAKE, game_make); put_jump(TAB_ADD, game_add); put_jump(TAB_ALL_ROWS, game_all_rows); put_jump(TAB_ADD_ROW, game_add_row);
    for (uint32_t i = 0; i < 16; i++) { uint8_t *p = (uint8_t *)at(0xE806090) + 16 * i; uint32_t v = 0x500 + i; memcpy(*(void **)p, &v, 4); }   /* the game's field numbers */

    /* both tabs, ours first, whichever is open, and as often as Settings open */
    uint32_t pages[2] = { 0, 0 };
    for (uint32_t open = 0; open < 10; open++) {
        struct list l; memset(&l, 0, sizeof l); l.a[0] = 0x5A; memory = 8; made = 0;
        open_settings(&l, open);
        assert(l.n == TABS_WANTED && COUNTS->opened == open + 1 && COUNTS->added == TABS_WANTED && made == (int)TABS_WANTED);
        for (uint32_t i = 0; i < l.n; i++) {
            struct tab *t = l.t[i];
            assert(t->vt == g_base + TAB_CLASS && !t->refs && !t->zero[0] && !t->zero[1] && t->open == (i == open) && !memcmp(t->pad, "\0\0\0\0\0\0\0", 7));
            assert(t->vt2 == l.t[0]->vt2 && t->help == l.t[0]->help && !strcmp(label(t->title), i ? "LEONIDA PLAY" : "LEONIDA"));
            pages[i] = t->page;
        }
        assert(l.t[0]->page != l.t[1]->page && l.t[0]->id != l.t[1]->id && l.t[0]->title != l.t[1]->title);
    }
    /* every row in one of the two and in no other tab */
    int rows = 0, in[2]; while (q((uint8_t *)at(ROW_LIST) + 8 * rows)) rows++;
    static uint32_t first[160];
    open_tab(pages[0]); in[0] = n_seen; memcpy(first, seen, sizeof first);
    for (int i = 0; i < in[0]; i++) if (!strcmp(label(first[i]), "No Clothing") || !strcmp(label(first[i]), "Prone")) abort();
    open_tab(pages[1]); in[1] = n_seen;
    int looks = 0; for (int i = 0; i < n_seen; i++) { looks += !strcmp(label(seen[i]), "Jason's Look"); for (int k = 0; k < in[0]; k++) assert(first[k] != seen[i]); }
    assert(looks == 1 && in[0] + in[1] == rows && in[0] > 20 && in[1] > 10 && all_called == 2);
    open_tab(0x8CB118F1); assert(!n_seen);

    /* the log: nothing while Settings were not opened, both, and one only when the game has no memory for the second */
    memset(COUNTS, 0, sizeof *COUNTS); tabs_tick(); assert(g_ok == CHECK_WAITS && strstr(g_check, "not opened"));
    for (int m = 2; m >= 0; m--) {
        struct list l; memset(&l, 0, sizeof l); memory = m; made = 0; open_settings(&l, 0);
        assert((int)l.n == m && (int)COUNTS->added == m); g_log[0] = 0;
        tabs_tick(); assert(!g_log[0]); tabs_tick(); tabs_tick();
        char want[64]; snprintf(want, sizeof want, "only %d of 2", m);
        assert(g_ok == (m == 2 ? CHECK_OK : CHECK_WRONG) && !!strstr(g_log, want) == (m < 2) && (m == 2 || strchr(g_log, '\n') == strrchr(g_log, '\n')));
    }
    g_fail = 1; g_log[0] = 0; tabs_tick(); assert(!g_log[0]);
    printf("%d rows in LEONIDA, %d in LEONIDA PLAY, none in both or in another tab\n", in[0], in[1]);
    return 0;
}
