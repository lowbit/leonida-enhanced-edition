/* The game's text lookup site. It is one of the LEONIDA tab's lines, a jump to the tab's names code, except while the
   radio borrows it: for the one-shot name capture, the wheel icon's hook, or both at once. Included by vipatch.c. */
#ifndef LEONIDA_NAMES_SITE_H
#define LEONIDA_NAMES_SITE_H
#include "data_radio.h"

#define NAMES_CODE  0xE818800u     /* own memory block, a line of g_names */
#define CAP_CAVE    0xE802300u     /* own memory block */
static const uint8_t CAP_SITE_PAY[8] = { JMP5(CAP_SITE, NAMES_CODE), 0x90, 0x90, 0x90 };   /* payload names jump */
static const uint8_t CAP_SITE_NEW[8] = { JMP5(CAP_SITE, CAP_CAVE), 0x90, 0x90, 0x90 };   /* site -> CAP_CAVE */
static const uint8_t CAP_SITE_ICON[8] = { JMP5(CAP_SITE, RI_ICONHOOK), 0x90, 0x90, 0x90 };  /* site -> RI_ICONHOOK */

#define RI_ICONNEXT 0xE802CA0u     /* own memory block: u64 the cave behind the icon hook, u64 sceKernelUsleep (icon.c struct IN) */

/* Who has the site: the capture, the icon hook, both (the hook in front, the capture behind it) or neither (names jump).
   -1 = unreadable or another mod's bytes. */
static int names_site_read(uint64_t base, int *capture, int *icon) {
    uint8_t site[8]; uint64_t next = 0;
    if (phys_rw(base + CAP_SITE, site, 8, 0)) return -1;
    *icon = !memcmp(site, CAP_SITE_ICON, 8);
    if (*icon && phys_rw(base + RI_ICONNEXT, &next, 8, 0)) return -1;
    *capture = *icon ? next == base + CAP_CAVE : !memcmp(site, CAP_SITE_NEW, 8);
    return *icon || *capture || !memcmp(site, CAP_SITE_PAY, 8) ? 0 : -1;
}
/* Only when this build's names code is there: every way through the site ends in it. In a game that an older Leonida
   patched it is not (2.0.0 has it at 0x8ECB880): the borrowed jump then stays, it still leads to that version's code.
   The cave behind the icon hook is set before the hook gets the site. */
static int names_site_set(uint64_t base, int capture, int icon) {
    uint64_t next = base + (capture ? CAP_CAVE : NAMES_CODE);
    const uint8_t *site = icon ? CAP_SITE_ICON : capture ? CAP_SITE_NEW : CAP_SITE_PAY;
    for (size_t i = 0; i < sizeof g_names / sizeof g_names[0]; i++) {
        uint8_t want[128], cur[128];
        const struct pline *l = &g_names[i];
        if (l->rva != NAMES_CODE) continue;
        if (l->n > sizeof want || line_new(base, l, want, sizeof want) != (int)l->n || phys_rw(base + l->rva, cur, l->n, 0) ||
            memcmp(cur, want, l->n)) return -1;
        if (icon && phys_rw(base + RI_ICONNEXT, &next, 8, 1)) return -1;
        return phys_rw(base + CAP_SITE, (void *)(uintptr_t)site, 8, 1);
    }
    return -1;
}
/* The capture or the icon hook takes the site or gives it back; the other one keeps its place. */
static int names_site_capture(uint64_t base, int on) {
    int capture, icon;
    if (names_site_read(base, &capture, &icon)) return -1;
    return capture == on ? 0 : names_site_set(base, on, icon);
}
static int names_site_icon(uint64_t base, int on) {
    int capture, icon;
    if (names_site_read(base, &capture, &icon)) return -1;
    return icon == on ? 0 : names_site_set(base, capture, on);
}
/* A payload killed while the radio had the site (restart, Payload Manager) leaves the borrowed jump in the game: the
   tab then read as "not originals" (60 s wait, tab skipped) and the radio found the site taken (no name capture, The
   Vault icon; console test 1, 2026-12-17). The run that borrowed it is gone, so the site goes back to the names jump
   before anything is checked. Only these two exact jumps are touched; the caves they point to stay as they are. */
static void names_site_reset(uint64_t base) {
    uint8_t site[8];
    if (phys_rw(base + CAP_SITE, site, 8, 0)) { lg("Radio: text lookup site %x not readable: not checked for an earlier run's jump", CAP_SITE); return; }
    const char *what = !memcmp(site, CAP_SITE_NEW, 8) ? "name capture" : !memcmp(site, CAP_SITE_ICON, 8) ? "icon hook" : NULL;
    if (!what) return;
    if (!names_site_set(base, 0, 0)) { lg("Radio: an earlier run's %s was still on the text lookup site: back to the names jump", what); return; }
    lg("Radio: the %s of another Leonida version is on the text lookup site: left there", what);
    notify("Another Leonida version is still in this game. Restart GTA VI to use this one.");
}
#endif
