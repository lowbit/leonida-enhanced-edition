/* Radio Volume row (1..10 = 10..100 %): its default, and which new value is the player's. Included by radio_runtime.h. */
#ifndef LEONIDA_RADIO_VOLUME_H
#define LEONIDA_RADIO_VOLUME_H
#include <stdint.h>
#define RADVOL_DEF  10u
/* guard (user 2026-12-03): a button press moves the row by 1. A jump (e.g. 7 -> 0, the game resetting the row) or 0 is not the player's choice:
   the last value goes back. Lowest real value is 1 (10 %). Polled every 50 ms (game loop): polled once a second, quick presses (6 -> 10) looked
   like a jump and were put back (#278). A jump to the default is Restore All or Restore Default. NULL = the player's, else why not. */
static const char *radvol_refused(uint32_t v, int last) {
    if (!v) return "0 not allowed";
    return v != RADVOL_DEF && ((int)v - last > 1 || last - (int)v > 1) ? "jump, not one step" : NULL;
}
#endif
