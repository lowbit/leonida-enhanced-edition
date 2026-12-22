/* A copy of the game's UI script module in a file, for a version it was never read on: the cash options need its script code
   (r22, part G). Read only, once: not when the file is there. Goes away when we have the file. Included by vipatch.c. */
#ifndef LEONIDA_UI_MODULE_H
#define LEONIDA_UI_MODULE_H
#ifdef SCRIPT_MODULE_VT
#define UM_FILE   DIR_ "/ui-module-" GAME_VERSION ".bin"
#define UM_USUAL  0x080414000000ull      /* where the module usually is */
#define UM_REC    0x88u                  /* a class record: +0x10 hash (12 B), +0x1C its number, +0x50 its module */
#define UM_MAX    0x800000u
struct um { uint64_t base, table; uint32_t count; };
static int g_um_done;
static uint64_t g_um_off;                /* the search through the script heap */
static int g_um_passes;
static uint64_t um_u64(const uint8_t *b, size_t o) { uint64_t v; memcpy(&v, b + o, 8); return v; }
static uint32_t um_u32(const uint8_t *b, size_t o) { uint32_t v; memcpy(&v, b + o, 4); return v; }
static int um_module(uint64_t base, struct um *m) {
    uint8_t h[0x38];
    if (!base || (base & 0xFFFF) || phys_rw(base, h, sizeof h, 0) || um_u64(h, 0) != g_base + SCRIPT_MODULE_VT) return 0;
    *m = (struct um){ base, um_u64(h, 0x30), um_u32(h, 0x28) };
    return m->count && m->count < 0x10000 && m->table > base && m->table - base < UM_MAX && !(m->table & 7);
}
static int um_is_ui(const struct um *m) {                       /* the ATM's class is in it */
    static uint8_t r[64 * UM_REC];
    for (uint32_t i = 0; i < m->count; i += 64) {
        uint32_t n = m->count - i < 64 ? m->count - i : 64;
        if (phys_rw(m->table + (uint64_t)i * UM_REC, r, n * UM_REC, 0)) return 0;
        for (uint32_t k = 0; k < n; k++)
            if (um_u64(r + k * UM_REC, 0x10) == 0x5595AE7A62A51C7Bull && um_u32(r + k * UM_REC, 0x18) == 0x5B70DEA0u) return 1;
    }
    return 0;
}
static int um_find(struct um *m) {                              /* 1 = found; else a piece of the heap per call */
    static uint8_t page[0x4000];
    static uint64_t seen[256];
    static uint32_t nseen;
    uint64_t heap = 0, size = 0, last = 0;
    if (!g_um_off) { nseen = 0; if (um_module(UM_USUAL, m) && um_is_ui(m)) return 1; }
    if (phys_rw(g_base + SCRIPT_HEAP, &heap, 8, 0) || heap < 0x10000000ull || phys_rw(g_base + SCRIPT_HEAP_SIZE, &size, 8, 0) ||
        size < 0x100000 || size > 0x4000000) return 0;
    for (int64_t t = now_ms() + 20; now_ms() < t && g_um_off < size; g_um_off += sizeof page) {
        if (size - g_um_off < sizeof page || phys_rw(heap + g_um_off, page, sizeof page, 0)) continue;
        for (size_t i = 0; i < sizeof page; i += 8) {           /* an object's first word is its class record */
            uint8_t r[0x58];
            uint64_t p = um_u64(page, i), base;
            if (p < 0x080000000000ull || p >= 0x090000000000ull || (p & 7) || p == last || phys_rw(p, r, sizeof r, 0)) continue;
            last = p;
            base = um_u64(r, 0x50);
            if (base >= p || p - base >= UM_MAX || (base & 0xFFFF)) continue;
            uint32_t k = 0;
            while (k < nseen && seen[k] != base) k++;
            if (k < nseen || nseen == 256) continue;
            seen[nseen++] = base;
            if (um_module(base, m) && um_is_ui(m)) return 1;
        }
    }
    if (g_um_off >= size) { g_um_off = 0; g_um_passes++; }
    return 0;
}
static void um_copy(const struct um *m) {
    static uint8_t h[0x180], page[0x4000];
    uint64_t end = m->table - m->base + (uint64_t)m->count * UM_REC;
    uint32_t holes = 0;
    if (phys_rw(m->base, h, sizeof h, 0)) return;
    for (size_t o = 0; o < sizeof h; o += 8) {                  /* the end: the last place the header points at, and what is there */
        uint64_t p = um_u64(h, o);
        if (p > m->base && p - m->base < UM_MAX && p - m->base > end) end = p - m->base;
    }
    end = (end + 0x20000) & ~0xFFFFull;
    FILE *f = fopen(UM_FILE ".tmp", "wb");
    int r = !f;
    for (uint64_t o = 0; !r && o < end; o += sizeof page) {
        if (proc_cr3(g_pid) != g_cr3) { r = 1; break; }         /* it closed meanwhile: never walk its freed page tables */
        if (phys_rw(m->base + o, page, sizeof page, 0)) { memset(page, 0, sizeof page); holes++; }
        r = fwrite(page, 1, sizeof page, f) != sizeof page;
    }
    if (f && fclose(f)) r = 1;
    if (!r) r = rename(UM_FILE ".tmp", UM_FILE) != 0;
    if (r) { unlink(UM_FILE ".tmp"); lg("UI module: " UM_FILE " NOT written"); return; }
    lg("UI module: %llx, %u classes, copied to " UM_FILE " (%llu bytes, %u pages were not in memory)", (unsigned long long)m->base,
       m->count, (unsigned long long)end, holes);
}
static void um_tick(void) {                                     /* once a second, in the game */
    struct stat st; struct um m;
    if (g_um_done || g_play_s < 30 || proc_cr3(g_pid) != g_cr3) return;
    if (!stat(UM_FILE, &st)) { g_um_done = 1; return; }
    if (um_find(&m)) { g_um_done = 1; um_copy(&m); }
    else if (g_um_passes >= 5) { g_um_done = 1; lg("UI module: not found, tried again at the next start"); }
}
static void um_new_game(void) { g_um_done = 0; g_um_off = 0; g_um_passes = 0; }
#else
static void um_tick(void) {}
static void um_new_game(void) {}
#endif
#endif
