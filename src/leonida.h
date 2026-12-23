/* What the program start (main.c) and the game cores (vipatch.c, compiled once per GTA VI version) share. */
#ifndef LEONIDA_H
#define LEONIDA_H
#include <stdint.h>
#include <time.h>
#include <sys/types.h>

#define VERSION   "2.2.0-test8"
/* 1 = the game itself is brought to give a Coke Baggie's effect (baggie/real.h, baggie_real.h), a build of its own to try the ways to it ("-real" in the
   log): not seen on a console yet. 0 = nothing of it is in the file, the effect is ours. */
#ifndef BAGGIE_REAL
#define BAGGIE_REAL 0
#endif
/* 0 = the Coke Baggie's picture in the wheel (bagpic.h) is left out, for a build that tries only the ways above ("-nopic" in the log) */
#ifndef BAGPIC
#define BAGPIC 1
#endif
#define DIR_      "/data/leonida-ee"
#define CFG       DIR_ "/settings.txt"
#define ST_FILE   DIR_ "/store.txt"
#define RADIO_DIR DIR_ "/radio"
#define OLD_DIR   "/data/vi-patch"       /* VI-Patch's folder */
/* the comment lines at the top of settings.txt (also put in place of VI-Patch's when its file is
   taken over). No version in it: the file outlives the build that wrote it. */
#define CFG_HEAD \
    "# Leonida Enhanced Edition: 1 = on, 0 = off.\n" \
    "# Set everything in the game: Settings > LEONIDA has a row for every option, and a change there is saved here,\n" \
    "# so there is no need to edit this file. It is read every time GTA VI starts.\n" \
    "# 40 FPS needs 120 Hz output (the 120 Hz switch does it); without it 40 FPS is left out.\n" \
    "# Use 60 FPS OR 40 FPS, not both.\n" \
    "# First person: R3 + D-pad Right. Freecam: R3 + D-pad Left. No clothing: R3 + D-pad Up.\n" \
    "# FOV: field of view from fov.txt (third person, fov=150), changed live while you play.\n\n"
/* store.txt as the payload writes it */
#define ST_DEFAULT_TEXT \
    "The Store needs a PSN connection and is not available offline.\n" \
    "You can change this text in " ST_FILE ".\n"

#pragma GCC visibility push(hidden)
/* one log and one kind of notification for the whole payload */
void lg(const char *fmt, ...);
void lg_step(const char *what);
void notify(const char *fmt, ...);
extern const char g_build[];         /* version and build number, for the log */
/* the game that runs now */
extern char g_gta_title[16];         /* find_gta: its title ID (game_titles in game_build.h; identify_game checks the code) */
extern int g_found_running;          /* the game was already running when this payload started (late load or restart) */
pid_t find_gta(void);
int64_t gta_age_ms(void);
int dropped_key(const char *k);      /* 1 = a feature VI-Patch had and Leonida Enhanced dropped */
#pragma GCC visibility pop

static int64_t now_ms(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}
#endif
