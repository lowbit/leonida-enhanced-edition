/* The settings of settings.txt and their patch groups. The lines and addresses are those of the version this is compiled
   for: game/<version>/ (shared.h and one data_*.h per part) on the include path. */
#ifndef LEONIDA_PATCHES_H
#define LEONIDA_PATCHES_H
#include <string.h>
#include "data_code.h"
#include "data_tab.h"
#include "data_world.h"
#include "data_radio.h"
#include "data_clothes.h"
#include "data_cash.h"

struct pgroup { const char *name; int def; int n; const struct pline *l; };
#define N_LINES(l) (int)(sizeof l / sizeof l[0])
#define LINES(l) N_LINES(l), l
#define ROW_LINES(l) l, N_LINES(l)
/* a setting the payload does with data alone, without code bytes: no lines */
static const struct pline NOT_HERE[] = LEFT_OUT;
#define PAYLOAD_DATA(here) 0, (here) ? NULL : NOT_HERE

/* Groups the code takes apart by line number: a version has them in this shape or not at all. */
#define IN_SHAPE(l) (N_LINES(l) != N_LINES(NOT_HERE))
#define SHAPE(l, n) _Static_assert(!IN_SHAPE(l) || N_LINES(l) == (n), #l ": another number of lines than the code expects")
SHAPE(gL, 4);     /* LENS_LINES of its own, then the force lines No Bloom shares (live_code.h) */
SHAPE(gGY, 6);    /* the constants, the code, the site */
SHAPE(gSS, 2);    /* the cave, the site */
SHAPE(gCAL, 2);   /* the cave, the site */
SHAPE(gW21, 3);   /* the cave, the projection site, the aspect site */
SHAPE(gW32, 3);
SHAPE(gV, 6);     /* the two caves first, the projection site last */
#define LENS_LINES 2
_Static_assert(!IN_SHAPE(gNB) || IN_SHAPE(gL), "No Bloom needs the force lines of No lens flare (gL)");
_Static_assert(!IN_SHAPE(gHZ) || IN_SHAPE(gHZK), "120 Hz needs its frame pacing (gHZK), or 60 FPS runs uneven");

/* The same list, in the same order, for every version: settings.txt is shared, and a setting a version does not have
   stays in the file. */
static const struct pgroup GROUPS[] = {
  {"60 FPS", 1, LINES(g0)},
  {"40 FPS", 0, LINES(g40)},
  {"1080p", 0, LINES(g1)},
  {"720p", 0, LINES(g720)},
  {"First person", 0, LINES(g2)},
  {"No Vignette", 0, LINES(g3)},
  {"No depth of field", 0, LINES(g4)},
  {"No lens flare", 0, LINES(gL)},
  {"No Motion Blur", 0, LINES(gMB)},
  {"No Bloom", 0, LINES(gNB)},
  {"No Camera Shake", 0, LINES(gCS)},
  {"Freecam", 0, LINES(gFC)},
  {"Gyro aim", 0, LINES(gGY)},
  {"120 Hz", 1, LINES(gHZ)},
  {"Custom radio", 0, LINES(gCRG)},
  {"Skip intro logos", 0, LINES(g5)},
  {"Weather fix", 1, PAYLOAD_DATA(HAS_WORLD)},
  {"Rain fix", 1, PAYLOAD_DATA(HAS_WORLD)},
  {"Water sun fix", 0, PAYLOAD_DATA(HAS_WORLD)},
  {"Close game fix", HAS_CLOSE_HANG, LINES(gX)},
  {"Remote Play vibration fix", 0, LINES(gRPV)},
  {"PS5 preset on PS5 Pro with PSSR", 0, LINES(gPS)},
  {"PS5 preset on PS5 Pro with TAA", 0, LINES(gPT)},
  {"PSSR auto exposure", 0, LINES(gPAE)},
  {"No Dark Edges", 0, LINES(gD)},
  {"No criminal profile", 0, LINES(gNCP)},
  {"Offline Store notice", 0, LINES(gSN)},
  {"Allow recording everywhere", 0, LINES(gAR)},
  {"Smooth steering", 0, LINES(gSS)},
  {"ATM cash steps", 0, LINES(gCA)},
  {"Cash keypad", 0, LINES(gCAK)},
  {"Gore dead bodies", 0, LINES(gGD)},
  {"Explosion dismemberment", 0, LINES(gEXD)},
  {"No clothing", 0, LINES(gNC)},
  {"Uncensored", 0, LINES(gUC)},
  {"Menu music off", 0, LINES(gMM)},
  {"Menu music radio", 0, LINES(gMR)},
  {"Unlock hidden settings", 1, LINES(g_names)},
  {"Update check", 1, PAYLOAD_DATA(1)},       /* update_check.c, on the home screen: nothing of it is in the game */
  {"Ultrawide 21:9", 0, LINES(gW21)},
  {"Ultrawide 32:9", 0, LINES(gW32)},
  {"FOV", 1, LINES(gV)},
};

/* 1 = this version of the game has it: its lines, or the payload's data work */
static int supported_setting(const struct pgroup *g) { return g->n ? IS_HERE(g->l) : !g->l; }
#endif
