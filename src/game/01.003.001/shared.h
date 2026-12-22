/* GTA VI 01.003.001: what the frame and more than one part use. All addresses are RVAs. */
#ifndef LEONIDA_SHARED_H
#define LEONIDA_SHARED_H
#include "pline.h"

#define PAD0               0xDF7FCB0u   /* pad 0 (CPad) */
#define ENTITY_POOL        0xDC0927Cu   /* stride, +0xC index table, +0x1C component array */
#define UI_TIME_FLAGS      0xAD0E3DCu   /* byte 0 bit 0x04 slow time (a wheel is open), byte 1 the game is paused */
#define GAME_TEXT_VTABLE   0xA313E10u   /* class of the game's text objects: station names, ATM prompts */
#define RADIO_PED          0xDBF8000u   /* player character */
#define RADIO_OBJECT       0xDC08A10u   /* station list and current selection */
#define TEXT_TAIL_LO       0x8EC92CCu   /* caves:ignore: bounds of the text tail, compared against only */
#define TEXT_TAIL_HI       0x8ECC000u   /* caves:ignore */
#define BSS_TAIL_LO        0xE6E1DA8u   /* caves:ignore: bounds of the bss tail, compared against only */
#define BSS_TAIL_HI        0xE6E4000u   /* caves:ignore */
#define OL_CAVE            0x8ECA500u   /* asm/ownload.asm */
#define OL_SITE            0x8389FC2u   /* CPad::Update after scePadReadState (the Gyro aim site) */
#define OL_S               0xE6E1E00u   /* {u64 mmap, u32 req, u32 prot, u64 result} */
#define OL_BACK            0x8389FC9u   /* the instruction after it */
#define GAME_LOCK          0x1040u   /* the game's critical section calls: lock, unlock */
#define GAME_UNLOCK        0xFF0u
static const char OL_HEX[] = "5051b801000000b903000000f00fb10df47881055958755b50515256574150415141524153554889e54883e4f0488d3dcc5a9305be000004008b15cd788105b9125000004983c8ff4531c9ff15af788105488905b8788105c705a6788105020000004889ec5d415b415a415941585f5e5a595883bbb005000000e94afa4bff";
#endif
