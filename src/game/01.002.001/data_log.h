/* GTA VI 01.002.001: what the log and the safety checks need. All addresses are RVAs. */
#ifndef LEONIDA_DATA_LOG_H
#define LEONIDA_DATA_LOG_H
#include "shared.h"

enum { TESTED_BY = 2 };   /* 2 = volunteers alone, nobody on our side can: before the first write everything is looked at, data included */
#define FRAME_COUNT        0xE799614u   /* u32, pictures the game made (native GET_FRAME_COUNT) */
#define PROFILES           0xC31F340u   /* u64 -> the criminal profiles */
#define SCRIPT_MODULE_VT   0xA2ACDF0u   /* vtable of a script module */
#define SCRIPT_HEAP        0xE7C5210u   /* caves:ignore: u64 the script heap, below the bss tail, only read */
#define SCRIPT_HEAP_SIZE   0xE7C5248u   /* caves:ignore: u64 its size */
#endif
