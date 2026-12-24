/* GTA VI 01.003.001, Uncensored: the Manifesticks in the shops (stickshop.h). All addresses are RVAs; the same data in both versions. */
#ifndef LEONIDA_DATA_SHOPS_H
#define LEONIDA_DATA_SHOPS_H
#include "shared.h"

/* Pointers to data the game loads; the u64 before each is the file it came from, 0 = none. */
#define SP_SHOPS      0xDC0B800u   /* +0x10 shop types with their menus, +0x20 what a shop type has, +0x30 what one shop has */
#define SP_PRICES     0xDC0C460u   /* +0x30 the price of each item */
/* (table, item, flag): does the item have this flag. The same twice, the second is the one the purchase asks. */
#define SP_ASK_SCRIPT 0x3790290u
#define SP_ASK_BUY    0x207DF40u

/* Whether a stick may be shown and bought is answered by us (own block, its switch is sp_state.price). Not a setting: stickshop.h puts it in. */
static const struct pline gSTK[] = {
  {0xe82c340, 91, "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "8b05dafcffff81fe73072106740e8b05d0fcffff81fee16b5838750a85c07406b801000000c3e9253ff6f4cccccccccc8b05aafcffff81fe73072106740e8b05a0fcffff81fee16b5838750a85c07406b801000000c3e9a51b85f3"},   /* asm/stick_ask.asm */
  {0x6c71905, 5, "e886e9b1fc", "e836aabb07"},   /* may it be shown: native 0x8A50F6947A775EB4 */
  {0x6c71c05, 5, "e886e6b1fc", "e836a7bb07"},   /* may it be bought: native 0xF79734D90E203BC7 */
  {0x55bf873, 5, "e8c8e6abfc", "e8f8ca2609"},   /* may it be bought: the purchase of an item */
};
#endif
