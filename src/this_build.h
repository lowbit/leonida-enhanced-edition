/* The one version of the game a part is built for: the folder game/<version> on the include path. For everything that
   is compiled once per version (the cores, the radio player, the Custom station tool). */
#ifndef LEONIDA_THIS_BUILD_H
#define LEONIDA_THIS_BUILD_H
#include "game_build.h"
/* Shared by game text objects, including station names and ATM prompts.
   This is the class RVA. The old 0xA7B7D20 was an absolute address. */
#define GAME_TEXT_VTABLE 0xA313E10u
#include "build.h"

static inline enum game_build game_build_check(uint64_t base, int (*read_bytes)(uint64_t, void *, size_t)) {
    return game_windows_check(game_signatures, sizeof game_signatures / sizeof game_signatures[0], base, read_bytes);
}
#endif
