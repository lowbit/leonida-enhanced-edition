/* Stand-ins for the parts this version of the game does not have (HAS_... 0 in game/<version>/data_*.h): the frame in
   vipatch.c calls every part the same way, a missing one does nothing. Included by vipatch.c. */
#ifndef LEONIDA_LEFT_OUT_H
#define LEONIDA_LEFT_OUT_H

#if !HAS_RADIO
static int radio_wanted(void) { return 0; }
static void names_site_reset(uint64_t base) { (void)base; }
static void radio_new_game(void) {}
static void radio_game_closed(void) {}
static int radio_label_live(void) { return 0; }
static int guest_in_game(void) { return 0; }
static void radio_attach(void) {}
static void radvol_tick(void) {}
static void rc_tick(void) {}
static void rc_pad(void) {}
static void rc_fast(void) {}
static void ri_label(void) {}
static void lv_tick(void) {}
#endif
#if !HAS_WORLD
static void world_new_game(void) {}
static void world_check(void) {}
static void world_tick(void) {}
static void rain_tick(void) {}
static void wf_tick(void) {}
static void gym_new_game(void) {}
static void gym_tick(void) {}
static int gmr_get(void) { return -1; }
static int gmr_set(int v) { (void)v; return -1; }
static void race_new_game(void) {}
static void race_tick(void) {}
static int rbr_get(void) { return -1; }
static int rbr_set(int v) { (void)v; return -1; }
static const char *const OR_JASON[] = { "off" }, *const OR_LUCIA[] = { "off" }, *const OR_JASON_PART[] = { "off" }, *const OR_LUCIA_PART[] = { "off" };
static void face_new_game(void) {}
static void face_tick(void) {}
static void face_early(void) {}
static int looks_need_block(void) { return 0; }
static int jar_get(void) { return -1; }
static int jar_set(int v) { (void)v; return -1; }
static int lur_get(void) { return -1; }
static int lur_set(int v) { (void)v; return -1; }
static int jhr_get(void) { return -1; }
static int jhr_set(int v) { (void)v; return -1; }
static int jbr_get(void) { return -1; }
static int jbr_set(int v) { (void)v; return -1; }
static int lhr_get(void) { return -1; }
static int lhr_set(int v) { (void)v; return -1; }
static void ws_tick(void) {}
static int ws_needs_block(uint64_t base) { (void)base; return 0; }
static int wfr_get(void) { return -1; }
static int wfr_set(int v) { (void)v; return -1; }
static int rfr_get(void) { return -1; }
static int rfr_set(int v) { (void)v; return -1; }
static int wsr_get(void) { return -1; }
static int wsr_set(int v) { (void)v; return -1; }
#endif
#if !HAS_CLOTHES
static void nc_new_game(void) {}
static void nc_pad(void) {}
static void nc_tick(void) {}
static void np_tick(void) {}
static int ncr_get(void) { return -1; }
static int ncr_set(int v) { (void)v; return -1; }
#endif
#if !HAS_CASH
static const struct { struct { int phase; } op; int drive; } g_ca;
static void ca_reset(void) {}
static void ca_tick(void) {}
static void ca_fast(void) {}
static int ca_on(void) { return -1; }
static int atm_get(void) { return -1; }
static int atm_set(int v) { (void)v; return -1; }
#endif
#endif
