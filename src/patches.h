/* The settings of settings.txt and their patch groups. The lines and addresses are those of the version this is compiled
   for: game/<version>/ (shared.h and one data_*.h per part) on the include path. */
#ifndef LEONIDA_PATCHES_H
#define LEONIDA_PATCHES_H
#include <stdlib.h>
#include <string.h>
#include "data_code.h"
#include "data_tab.h"
#include "data_world.h"
#include "data_radio.h"
#include "data_clothes.h"
#include "data_cash.h"
#include "face_numbers.h"

struct pgroup { const char *name; int def; int n; const struct pline *l; };
#define N_LINES(l) (int)(sizeof l / sizeof l[0])
#define LINES(l) N_LINES(l), l
#define ROW_LINES(l) l, N_LINES(l)
/* a setting the payload does with data alone, without code bytes: no lines */
static const struct pline NOT_HERE[] = LEFT_OUT;
#define PAYLOAD_DATA(here) 0, (here) ? NULL : NOT_HERE

/* the settings of Jason's Look and Lucia's Look (faces.h), one for each face, and of the rows for their hair and beard alone: first the own one */
#define JASON_AS(name, ...) "Jason as " name,
#define LUCIA_AS(name, ...) "Lucia as " name,
#define JASON_SETTING(name, ...) {"Jason as " name, 0, PAYLOAD_DATA(HAS_WORLD)},
#define LUCIA_SETTING(name, ...) {"Lucia as " name, 0, PAYLOAD_DATA(HAS_WORLD)},
#define JASON_HAIR_AS(name, ...) "Jason hair as " name,
#define JASON_BEARD_AS(name, ...) "Jason beard as " name,
#define LUCIA_HAIR_AS(name, ...) "Lucia hair as " name,
#define JASON_HAIRS FACE_JASON(JASON_HAIR_AS) JASON_FACES(JASON_HAIR_AS)
#define JASON_BEARDS FACE_JASON(JASON_BEARD_AS) JASON_BEARDED(JASON_BEARD_AS)
#define LUCIA_HAIRS FACE_LUCIA(LUCIA_HAIR_AS) LUCIA_FACES(LUCIA_HAIR_AS)
#define JASON_HAIR_SETTING(name, ...) {"Jason hair as " name, 0, PAYLOAD_DATA(HAS_WORLD)},
#define JASON_BEARD_SETTING(name, ...) {"Jason beard as " name, 0, PAYLOAD_DATA(HAS_WORLD)},
#define LUCIA_HAIR_SETTING(name, ...) {"Lucia hair as " name, 0, PAYLOAD_DATA(HAS_WORLD)},

/* How strong Smooth steering is: a setting of its own beside the on / off one, so that "Smooth steering=1" keeps its meaning. */
#define SS_STRENGTH "Smooth steering strength"
#define SS_LEVELS 3
#define SS_MEDIUM 2

/* Groups the code takes apart by line number: a version has them in this shape or not at all. */
#define IN_SHAPE(l) (N_LINES(l) != N_LINES(NOT_HERE))
#define SHAPE(l, n) _Static_assert(!IN_SHAPE(l) || N_LINES(l) == (n), #l ": another number of lines than the code expects")
SHAPE(gL, 4);     /* LENS_LINES of its own, then the force lines No Bloom shares (live_code.h) */
SHAPE(gGY, 6);    /* the constants, the code, the site */
SHAPE(gSS, 2);    /* the cave, the site */
SHAPE(gPRN, 9);   /* the cave and its site, the aim cave and its six */
SHAPE(gRL, 3);    /* the cave, the two sites */
SHAPE(gPH, 2);    /* the cave, the site */
SHAPE(gCD, 3);    /* the cave, the two sites */
SHAPE(gLH, 3);    /* the cave, the two sites */
SHAPE(gMK, 1);
SHAPE(gSI, 2);    /* the cave, the site */
SHAPE(gFP, 2);    /* the cave, the site */
SHAPE(gCAL, 2);   /* the cave, the site */
SHAPE(gW21, 3);   /* the cave, the projection site, the aspect site */
SHAPE(gW32, 3);
SHAPE(gV, 6);     /* the two caves first, the projection site last */
#define LENS_LINES 2
_Static_assert(!IN_SHAPE(gNB) || IN_SHAPE(gL), "No Bloom needs the force lines of No lens flare (gL)");
_Static_assert(!IN_SHAPE(gHZ) || IN_SHAPE(gHZ1), "120 Hz needs hzkeep.asm (gHZ1), or the output changes three times at the start");
_Static_assert(!IN_SHAPE(gHZ) || IN_SHAPE(gHZK), "120 Hz needs its frame pacing (gHZK), or 60 FPS runs uneven");

/* The same list, in the same order, for every version: settings.txt is shared, and a setting a version does not have
   stays in the file. */
#define CD_FOOT "Camera distance"
#define CD_RIDE "Vehicle camera distance"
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
  {"No Heat Haze", 0, LINES(gHH)},
  {"No Yellow Tint", 0, LINES(gYT)},
  {"FPS counter", 0, LINES(gFP)},
  {"No Camera Shake", 0, LINES(gCS)},
  {CD_FOOT, 0, PAYLOAD_DATA(IN_SHAPE(gCD))},   /* these two hold a number, camera_distance.h */
  {CD_RIDE, 0, PAYLOAD_DATA(IN_SHAPE(gCD))},
  {"Freecam", 0, LINES(gFC)},
  {"Prone", 0, LINES(gPRN)},
  {"Gyro aim", 0, LINES(gGY)},
  {"120 Hz", 1, LINES(gHZ)},
  {"VRR low FPS", 0, PAYLOAD_DATA(IN_SHAPE(gHZ))},   /* vrr.h: the frame lock alone */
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
  {"Lock criminal profile", 0, LINES(gPH)},
  {"No relationship loss", 0, LINES(gRL)},
  {"No workout", 0, PAYLOAD_DATA(HAS_WORLD)},
  {"No rubber banding", 0, PAYLOAD_DATA(HAS_WORLD)},
  LUCIA_FACES(LUCIA_SETTING)
  JASON_FACES(JASON_SETTING)
  FACE_JASON(JASON_HAIR_SETTING) JASON_FACES(JASON_HAIR_SETTING)
  FACE_JASON(JASON_BEARD_SETTING) JASON_BEARDED(JASON_BEARD_SETTING)
  FACE_LUCIA(LUCIA_HAIR_SETTING) LUCIA_FACES(LUCIA_HAIR_SETTING)
  {"More map markers", 0, LINES(gMK)},
  {"First person sights", 0, LINES(gSI)},
  {"Offline Store notice", 0, LINES(gSN)},
  {"Allow recording everywhere", 0, LINES(gAR)},
  {"Smooth steering", 0, LINES(gSS)},
  {SS_STRENGTH, SS_MEDIUM, PAYLOAD_DATA(IS_HERE(gSS))},   /* 1 light, 2 medium, 3 strong; no bytes of its own */
  {"ATM cash steps", 0, LINES(gCA)},
  {"Cash keypad", 0, LINES(gCAK)},
  {"Gore dead bodies", 0, LINES(gGD)},
  {"Explosion dismemberment", 0, LINES(gEXD)},
  {"No clothing", 0, LINES(gNC)},
  {"Uncensored", 0, LINES(gUC)},
  {"Menu music off", 0, LINES(gMM)},
  {"Menu music radio", 0, LINES(gMR)},
  {"Unlock hidden settings", 1, LINES(g_names)},
  {"On / off messages", 1, PAYLOAD_DATA(1)},  /* switched.h: nothing of it is in the game */
  {"Update check", 1, PAYLOAD_DATA(1)},       /* update_check.c, on the home screen: nothing of it is in the game */
  {"Ultrawide 21:9", 0, LINES(gW21)},
  {"Ultrawide 32:9", 0, LINES(gW32)},
  {"FOV", 1, LINES(gV)},
};
#define N_GROUPS (int)(sizeof GROUPS / sizeof GROUPS[0])

/* What a line of settings.txt says: on or off, for the camera's distance the percentage. There 0 is the game's own, and so is 100 and
   everything that is no number from 70 to 200. */
#define CD_MIN 70
#define CD_MAX 200
__attribute__((unused)) static int cfg_value(const char *name, const char *v) {
    if (!strcmp(name, SS_STRENGTH)) { int s = atoi(v); return s < 1 || s > SS_LEVELS ? SS_MEDIUM : s; }
    if (strcmp(name, CD_FOOT) && strcmp(name, CD_RIDE)) return atoi(v) != 0;
    long n = strtol(v, NULL, 10);
    return n < CD_MIN || n > CD_MAX || n == 100 ? 0 : (int)n;
}
/* 1 = the line names a percentage we do not have, or no number: it counts as the game's own, and the log says so */
__attribute__((unused)) static int cfg_ignored(const char *name, const char *v) {
    if ((strcmp(name, CD_FOOT) && strcmp(name, CD_RIDE)) || cfg_value(name, v)) return 0;
    char *end; long n = strtol(v, &end, 10);
    return end == v || end[strspn(end, " \t\r\n")] || (n != 0 && n != 100);
}
/* 1 = this version of the game has it: its lines, or the payload's data work */
static int supported_setting(const struct pgroup *g) { return g->n ? IS_HERE(g->l) : !g->l; }
#endif
