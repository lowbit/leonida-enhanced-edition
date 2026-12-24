/* GTA VI 01.002.001, Uncensored: the Manifesticks in the shops (stickshop.h). All addresses are RVAs; the same data in both versions. */
#ifndef LEONIDA_DATA_SHOPS_H
#define LEONIDA_DATA_SHOPS_H
#include "shared.h"

/* Pointers to data the game loads; the u64 before each is the file it came from, 0 = none. */
#define SP_SHOPS      0xDCEF3D0u   /* +0x10 shop types with their menus, +0x20 what a shop type has, +0x30 what one shop has */
#define SP_PRICES     0xDCF0030u   /* +0x30 the price of each item */
/* (table, item, flag): does the item have this flag. The same twice, the second is the one the purchase asks. */
#define SP_ASK_SCRIPT 0x38A8D70u
#define SP_ASK_BUY    0x20D9EC0u

/* Whether a stick may be shown and bought is answered by us (own block, its switch is sp_state.price). Not a setting: stickshop.h puts it in. */
static const struct pline gSTK[] = {
  {0xe82c340, 91, "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "8b05dafcffff81fe73072106740e8b05d0fcffff81fee16b5838750a85c07406b801000000c3e905ca07f5cccccccccc8b05aafcffff81fe73072106740e8b05a0fcffff81fee16b5838750a85c07406b801000000c3e925db8af3"},   /* asm/stick_ask.asm */
  {0x6d562d5, 5, "e8962ab5fc", "e86660ad07"},   /* may it be shown: native 0x8A50F6947A775EB4 */
  {0x6d565d5, 5, "e89627b5fc", "e8665dad07"},   /* may it be bought: native 0xF79734D90E203BC7 */
  {0x56c8943, 5, "e87815a1fc", "e8283a1609"},   /* may it be bought: the purchase of an item */
};
#endif
