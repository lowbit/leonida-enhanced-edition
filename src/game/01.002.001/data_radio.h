/* GTA VI 01.002.001: Custom radio and the menu music radio. All addresses are RVAs. */
#ifndef LEONIDA_DATA_RADIO_H
#define LEONIDA_DATA_RADIO_H
#include "shared.h"

/* Not in this build: at HAS_RADIO 1 the core compiles its code, and every address without a value here stops the build. */
#define HAS_RADIO 0
static const struct pline gCRG[] = LEFT_OUT;
static const struct pline gMR[] = LEFT_OUT;
#endif
