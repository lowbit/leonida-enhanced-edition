/* GTA VI 01.002.001: weather, rain, water, clock. All addresses are RVAs. */
#ifndef LEONIDA_DATA_WORLD_H
#define LEONIDA_DATA_WORLD_H
#include "shared.h"

/* Not in this build: at HAS_WORLD 1 the core compiles its code, and every address without a value here stops the build. */
#define HAS_WORLD 0
static const struct pline gWR[] = LEFT_OUT;
/* Weather fix's season cave of 1.2.0 (g6 there: cave 0x8F6A400, site 0x151BF25): asm/season.asm in this folder. */
static const struct pline gSE[] = LEFT_OUT;
#endif
