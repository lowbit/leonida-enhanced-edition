/* The game's memory by its page tables: physical memory access (page walk + direct map). main.c reads the code windows
   of game_build.h with it; the cores (vipatch.c) read and write the game. */
#ifndef LEONIDA_PHYS_MEM_H
#define LEONIDA_PHYS_MEM_H

static uint64_t eboot_base(pid_t pid) {
    uint32_t h;
    if (kernel_dynlib_handle(pid, "eboot.bin", &h)) return 0;
    intptr_t b = kernel_dynlib_mapbase_addr(pid, h);
    return b > 0 ? (uint64_t)b : 0;
}
static uint64_t g_dmap, g_cr3;
static uint64_t proc_cr3(pid_t pid) {
    intptr_t proc = kernel_get_proc(pid);
    if (!proc || !KERNEL_OFFSET_VMSPACE_VM_PMAP) return 0;
    uint64_t vms = (uint64_t)kernel_getlong(proc + KERNEL_OFFSET_PROC_P_VMSPACE);
    uint64_t d[2];
    if (!vms || kernel_copyout((intptr_t)(vms + KERNEL_OFFSET_VMSPACE_VM_PMAP + 32), d, sizeof d)) return 0;
    g_dmap = d[0] - d[1];
    return d[1];
}
static uint64_t v2p(uint64_t va, uint64_t *lim) {
    uint64_t e = g_cr3 & 0x000ffffffffff000ull;
    for (int sh = 39; sh >= 12; sh -= 9) {
        e = (uint64_t)kernel_getlong((intptr_t)(g_dmap + e + ((va >> sh) & 0x1ff) * 8));
        if (!(e & 1)) return (uint64_t)-1;
        if ((e & 0x80) || sh == 12) {
            e &= (1ull << 52) - (1ull << sh);
            e |= va & ((1ull << sh) - 1);
            if (lim) *lim = (e | ((1ull << sh) - 1)) + 1;
            return e;
        }
        e &= 0x000ffffffffff000ull;
    }
    return (uint64_t)-1;
}
static int phys_rw(uint64_t va, void *buf, size_t len, int wr) {
    uint8_t *p = buf;
    while (len) {
        uint64_t lim = 0, pa = v2p(va, &lim);
        if (pa == (uint64_t)-1) return -1;
        size_t c = (size_t)(lim - pa); if (c > len) c = len;
        if (!c || lim <= pa) return -1;                       /* odd page entry: never loop forever */
        int r = wr ? kernel_copyin(p, (intptr_t)(g_dmap + pa), c) : kernel_copyout((intptr_t)(g_dmap + pa), p, c);
        if (r) return -1;
        va += c; p += c; len -= c;
    }
    return 0;
}
#endif
