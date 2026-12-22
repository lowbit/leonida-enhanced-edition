#ifndef LEONIDA_GAME_BUILD_H
#define LEONIDA_GAME_BUILD_H

#include <stdint.h>
#include <string.h>
#include <sys/types.h>

/* GTA VI title IDs the code check is run on. Tested on PPSA38500. PPSA01547 (EU and worldwide) and PPSA29660 (Japan)
   are reported to run the same 01.003.001 program: they are taken only when every window of a version (game_signatures)
   matches exactly, so any other program is refused as another build is. */
static const char *const game_titles[] = { "PPSA38500", "PPSA01547", "PPSA29660" };
static inline int game_title_known(const char *tid) {
    for (size_t i = 0; i < sizeof game_titles / sizeof game_titles[0]; i++)
        if (!strcmp(tid, game_titles[i])) return 1;
    return 0;
}

/* PPSA38500 has the same title ID on every version, so the code itself is compared: 16 bytes at a few places
   (game_signatures in game/<version>/build.h), whose relative operands are stable across load bases. Never use a patch
   site there: restarting Leonida must identify an already patched game too. */
struct game_window { uint32_t rva; uint8_t bytes[16]; };

enum game_build { GAME_UNREADABLE, GAME_MISMATCH, GAME_MATCH };

static inline enum game_build game_windows_check(const struct game_window *w, size_t n, uint64_t base,
                                                 int (*read_bytes)(uint64_t, void *, size_t)) {
    uint8_t buf[sizeof w->bytes];
    if (!base) return GAME_UNREADABLE;
    for (size_t i = 0; i < n; i++) {
        if (read_bytes(base + w[i].rva, buf, sizeof buf)) return GAME_UNREADABLE;
        size_t z = 0;
        while (z < sizeof buf && !buf[z]) z++;
        if (z == sizeof buf) return GAME_UNREADABLE;   /* a page not filled in yet: try again, never a verdict */
        if (memcmp(buf, w[i].bytes, sizeof buf)) return GAME_MISMATCH;
    }
    return GAME_MATCH;
}

/* What main.c knows about one version of the game: its windows and the core (vipatch.c) compiled for it. */
struct game_core {
    const char *version;
    const struct game_window *windows;
    size_t nwindows;
    int (*settings)(void);   /* how many settings this build has for that version; 0 = not ready (GAME_READY): leave the game alone */
    void (*run)(pid_t pid, uint64_t base, uint64_t cr3);   /* patch the game and follow it until it closes; cr3 = the page
                                table the code was checked through, so a game that closed since then is noticed */
};
/* The core whose windows all match. GAME_MISMATCH only when no version can match any more: as long as the windows of
   one of them cannot be read, the answer is "try again". */
static inline enum game_build game_pick(const struct game_core *const *cores, size_t n, uint64_t base,
                                        int (*read_bytes)(uint64_t, void *, size_t), const struct game_core **core) {
    enum game_build result = GAME_MISMATCH;
    for (size_t i = 0; i < n; i++) {
        enum game_build b = game_windows_check(cores[i]->windows, cores[i]->nwindows, base, read_bytes);
        if (b == GAME_MATCH) { *core = cores[i]; return b; }
        if (b == GAME_UNREADABLE) result = b;
    }
    return result;
}
#endif
