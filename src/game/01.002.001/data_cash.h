/* GTA VI 01.002.001: cash steps and keypad. All addresses are RVAs. */
#ifndef LEONIDA_DATA_CASH_H
#define LEONIDA_DATA_CASH_H
#include "shared.h"

#define HAS_CASH 1

#define CA_KB_TEXT         0xC374BFCu   /* caves:ignore: the game's keyboard: the text typed (UTF-16) */
#define CA_KB_STATE        0xC3757FCu   /* caves:ignore: struct ca_kb */
#define CA_SYS_PAD         0xE065FC8u   /* caves:ignore: u8, the system has the pad (bit 31 of its data, CPad::Update) */
#define CA_GOT             0xA3EA780u   /* GOT slot of scePadReadState (gta6re/atlas/imports.csv) */
#define CA_HEAP_PTR        0xE7C5210u   /* caves:ignore: the game's u64 script heap pointer, below the bss tail */
#define CA_HEAP_SZ         0xE7C5248u   /* caves:ignore: its size (default 0xD00000) */
#define CA_MOD_VT          0xA2ACDF0u   /* vtable of a script module */
#define CA_CLOCK           0xE799610u   /* caves:ignore: the game's i32 clock in ms (native 0x6BC4590, the ATM counts by it) */
#define CA_N_ATM           0x859   /* numbers of the script classes (cash_picker.h): where the search starts */
#define CA_N_ATM_STEP      0x4C7   /* same in every version */
#define CA_N_BM            0xCCA
#define CA_N_BM_AMT        0xD73
#define CA_AL_ALLOC        0xF9AB60u
#define CA_KP_UPDATE       0x2567FA0u
#define CA_KP_OPEN         0x6F55D20u
#define CA_KP_KB_OPEN      0xC375800u   /* u8, 1 from the dialog's start until the update has closed it */
#define CA_HQ_STATE        0xE7C5C00u   /* caves:ignore: where HQ Cash Control 1.1.2 and 1.1.8 keep their state, only read (cash.h) */

/* ATM cash steps (payload only, own block; asm/cash_pad.asm, after Amirreza-HQ's hq-cash-control, MIT):
   pad read hook 317 B at 0xE803900, state at 0xE803A80. The payload points the scePadReadState GOT slot 0xA3EA780 at
   it (ca_apply in cash.h, game stopped); the stepping itself is payload code (cash.h). */
static const struct pline gCA[] = {
  {0xe803900, 317, "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "534154415589fb4989f44c8d2d6f01000041ff550049ff453085c00f85160100004d85e40f840d010000458b5508450b55380f84ff00000041ff452c41817d2c2c010000760d4189450841894538e9e40000004531d241837d0800450f45550c418b142489d181e1ffffff7f450fb6442408450fb64c240985c975134183f828730d4183f928730741837d1c00750441895d1c41395d1c753b418a44240585d2790c31c94531c04531c9b080eb0e4589d3450b5d384121cb45895d3841894d104588451845884d194188451b41ff4514450b55384589d341f7d34421da41f7c20003000074086641c7442408000041837d0800743c41817d0cffffff7f750941c74424048080808041807d1a00740641c64424048041395d1c751685d27812418b4d24413b4d28740841894d28410b55204189142431c0415d415c5bc3"},
};
/* ATM cash steps, object hook (asm/cash_alloc.asm, state at 0xE81C100): the script VM's object maker reports new cash
   screens. Put in and taken out by cash.h (ca_on, ca_off), not a settings group. */
static const struct pline gCAL[] = {
  {0xe81c000, 87, "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "488d05f9000000483b187417483b58087411483b5810740b483b58187405e93deb77f24883ec08ff742418ff742418e82ceb77f24883c4184885c07419b901000000488d15b7000000f00fc14a2083e10f488944ca30c3"},
  {0xf9a6e1, 5, "e87a040000", "e81a19880d"},   /* call 0xF9AB60 (allocation) -> cave */
};
/* Cash keypad (asm/cash_keypad.asm, state at 0xE81C300): the main loop's call of the game's keyboard update opens that
   keyboard first when cash.h asks for it. */
static const struct pline gCAK[] = {
  {0xe81c200, 74, "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "8b05fa0000003b05f8000000743750b900010000833de195b5fd00741b803ddc95b5fd007512488d3de3000000e8ee9a73f88b0dc495b5fd58890dc90000008905bf000000e956bdd4f3"},
  {0xe8fec5, 5, "e8d6806d01", "e836c3980d"},   /* call 0x2567FA0 (keyboard update) -> cave */
};
#endif
