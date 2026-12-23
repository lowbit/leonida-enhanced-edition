/* The LEONIDA tab's tables hold pointers. data_tab.h has them for an eboot at TAB_BASE, where every console up to
   firmware 13.60 loads it; from 14.00 on the console picks another place at each start. g_names_ptrs lists the words that
   are pointers (made by src/port/layout.py, checked by src/port/check_base.py), and line_new moves them to where this game is.
   Everything else Leonida writes holds distances only. So a line's new bytes are always read with line_new, to write them
   and to recognise them. Included by vipatch.c after hexb. */
#ifndef LEONIDA_TAB_BASE_H
#define LEONIDA_TAB_BASE_H
#include <string.h>
#include "data_tab.h"

#define TAB_BASE    0x400000u
/* The tab's read-only part (row records, strings, lists) in Leonida's own block; its menu objects are in the bss tail. */
#define TAB_LO      0xE804EC0u
#define TAB_HI      0xE80B000u   /* caves:ignore: exclusive upper bound (src/port/tabrows.py TAB_END) */
#define N_TAB_PTRS  (sizeof g_names_ptrs / sizeof g_names_ptrs[0])

/* The first of the line's pointers in g_names_ptrs, which is sorted; go on while tab_ptr_in. */
static size_t tab_ptr_first(const struct pline *l) {
    size_t lo = 0, hi = N_TAB_PTRS;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (g_names_ptrs[mid] < l->rva) lo = mid + 1; else hi = mid;
    }
    return lo;
}
static int tab_ptr_in(const struct pline *l, size_t i) { return i < N_TAB_PTRS && g_names_ptrs[i] + 8 <= l->rva + l->n; }

/* The bytes of one patch line for a game whose eboot is at base. max is at least the line's length. */
static int line_new(uint64_t base, const struct pline *l, uint8_t *b, int max) {
    int n = hexb(l->new_, b, max);
    if (base == TAB_BASE || n < (int)l->n) return n;
    for (size_t i = tab_ptr_first(l); tab_ptr_in(l, i); i++) {
        uint8_t *at = b + (g_names_ptrs[i] - l->rva);
        uint64_t v;
        memcpy(&v, at, 8);
        v += base - TAB_BASE;
        memcpy(at, &v, 8);
    }
    return n;
}

/* A tab line in the bss tail is one of the menu objects (104 B: list links, the game's item vtable, two pointers into
   our row records) or a pointer list of them; the 2.0.0 rows' menu objects (104 B) are in the own block. The game links
   them into its settings menu, so it may write their other fields once the tab is used. Such a line is ours when every
   pointer of it into our own areas (tab tables or bss tail) is still there; another mod's data never carries those. */
static int tab_obj_ours(uint64_t base, const struct pline *l, const uint8_t *cur, const uint8_t *nw) {
    if ((l->rva < BSS_TAIL_LO || l->rva + l->n > BSS_TAIL_HI) && (l->n != 104 || l->rva < TAB_LO || l->rva + l->n > TAB_HI))
        return 0;
    int sig = 0;
    for (size_t i = tab_ptr_first(l); tab_ptr_in(l, i); i++) {
        uint32_t o = g_names_ptrs[i] - l->rva;
        uint64_t v;
        memcpy(&v, nw + o, 8);
        v -= base;
        if (!((v >= TAB_LO && v < TAB_HI) || (v >= BSS_TAIL_LO && v < BSS_TAIL_HI))) continue;
        if (memcmp(cur + o, nw + o, 8)) return 0;
        sig++;
    }
    return sig > 0;
}
#endif
