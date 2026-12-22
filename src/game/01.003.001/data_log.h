/* GTA VI 01.003.001: what the log and the safety checks need. All addresses are RVAs. */
#ifndef LEONIDA_DATA_LOG_H
#define LEONIDA_DATA_LOG_H
#include "shared.h"

enum { TESTED_BY = 1 };   /* 1 = us, on our own console */
#define FRAME_COUNT        0xE6B5D34u   /* u32, pictures the game made (native GET_FRAME_COUNT) */
#define PROFILES           0xC282B30u   /* u64 -> the criminal profiles */
#endif
