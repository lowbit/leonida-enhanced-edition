/* GTA VI 01.002.001: what the log and the safety checks need. All addresses are RVAs. */
#ifndef LEONIDA_DATA_LOG_H
#define LEONIDA_DATA_LOG_H
#include "shared.h"

#define FRAME_COUNT        0xE799614u   /* u32, pictures the game made (native GET_FRAME_COUNT) */
#define PROFILES           0xC31F340u   /* u64 -> the criminal profiles */
#define SCRIPT_MODULE_VT   0xA2ACDF0u   /* vtable of a script module */
#define SCRIPT_HEAP        0xE7C5210u   /* caves:ignore: u64 the script heap, below the bss tail, only read */
#define SCRIPT_HEAP_SIZE   0xE7C5248u   /* caves:ignore: u64 its size */
#define OLDER_SITE         0x1F6B340u   /* the text lookup, where Leonida 1.2.0 jumps to its names code: such a game is left alone */
#define OLDER_NAMES        0x8F6B880u   /* caves:ignore: that code */
#endif
