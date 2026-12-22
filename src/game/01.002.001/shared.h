/* GTA VI 01.002.001: what the frame and more than one part use. All addresses are RVAs. */
#ifndef LEONIDA_SHARED_H
#define LEONIDA_SHARED_H
#include "pline.h"

#define PAD0               0xE063630u   /* pad 0 (CPad) */
#define ENTITY_POOL        0xDCECE4Cu   /* stride, +0xC index table, +0x1C component array */
#define UI_TIME_FLAGS      0xADB71ACu   /* byte 0 bit 0x04 slow time (a wheel is open), byte 1 the game is paused */
#define GAME_TEXT_VTABLE   0xA3B7D20u   /* class of the game's text objects: station names, ATM prompts */
#define PLAYER_PED         0xDCDBCB0u   /* player character */
#define RADIO_OBJECT       0xDCEC6C0u   /* station list and current selection */
#define TEXT_TAIL_LO       0x8F692DCu   /* caves:ignore: bounds of the text tail, compared against only */
#define TEXT_TAIL_HI       0x8F6C000u   /* caves:ignore */
#define BSS_TAIL_LO        0xE7C54E8u   /* caves:ignore: bounds of the bss tail, compared against only */
#define BSS_TAIL_HI        0xE7C8000u   /* caves:ignore */
#define OL_CAVE            0x8F69380u   /* asm/ownload.asm */
#define OL_SITE            0x8412402u   /* CPad::Update after scePadReadState (the Gyro aim site) */
#define OL_S               0xE7C5500u   /* {u64 mmap, u32 req, u32 prot, u64 result} */
#define OL_BACK            0x8412409u   /* the instruction after it */
#define GAME_LOCK          0x1050u   /* the game's critical section calls: lock, unlock */
#define GAME_UNLOCK        0x1000u
static const char OL_HEX[] = "5051b801000000b903000000f00fb10d74c185055958755b50515256574150415141524153554889e54883e4f0488d3d4c6c8905be000004008b154dc18505b9125000004983c8ff4531c9ff152fc1850548890538c18505c70526c18505020000004889ec5d415b415a415941585f5e5a595883bbb005000000e90a904aff";
#endif
