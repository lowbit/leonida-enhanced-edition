/* GTA VI 01.002.001: frame rate, picture, camera, controls and the other code lines. All addresses are RVAs. */
#ifndef LEONIDA_DATA_CODE_H
#define LEONIDA_DATA_CODE_H
#include "shared.h"

#define UW_CAVE            0x8F6A220u
#define FOV_S              0xE7C7F80u   /* u32 percent, third person (0 = not set) */
#define FOV_SFP            0xE7C7F88u   /* u32 percent, first person */
#define FOV_HOOK           0x8F6A2C1u
#define UW_SITE            0x196C03Cu
#define HZ_GOT             0xA3EAA00u   /* GOT slot: sceVideoOutOpen */
#define HZ_CAVE            0x8F6BE00u
#define HZ_S               0xE7C7E80u   /* bss: real, isp, cfg (u64), stat, r1, r2, handle (u32) */
#define FRAME_US           0xE3BE220u
#define FRAMELOCK          0xE7BBB08u   /* u8 requested frame lock, 0xFF = auto: writing it makes the game redo SetFlipRate */
#define FC_S               0xE7C7E00u
#define CF_MODS_PTR        0xD797170u   /* u64 -> array of modifier pointers (index = what the override slot takes) */
#define CF_MODS_N          0xD797178u   /* u16 count */
#define CF_DICT_PTR        0xD797188u   /* u64 -> 16-byte {u32 joaat(name), u32, u64 modifier}, sorted ascending (unsigned) */
#define CF_DICT_N          0xD797190u   /* u16 count */
#define CF_OV_IDX          0xD79C5A4u   /* i32: override slot, applied every frame while CF_OV_ON == 1 */
#define CF_OV_STR          0xD79C5A8u   /* f32 strength */
#define CF_OV_ON           0xD79C5ACu   /* u8 */
/* timecycle field numbers: entries inserted by an update shift them, their names stay */
enum {
    CF_SATURATION = 654,
    CF_TINT_R = 679, CF_TINT_G = 680, CF_TINT_B = 681,
    CF_PHOTO_GRADE = 984, CF_PHOTO_SATURATION = 1003, CF_PHOTO_CONTRAST = 1007
};
#define GAME_SETTINGS      0xE76F510u   /* u64 -> object, +8 the settings the menu edits */
#define GAME_FPFOV     0x8ECu   /* settings obj+0x8EC: game's MO_FPS_FOV (uint 0..20, default 13), read only, for the log; same in every version */
#define GAME_FPFOV_VEH 0x8F0u   /* obj+0x8F0: MO_FPS_VEH_FOV (uint 0..20, default 10), read only; same in every version */

/* Not in this build yet: the lines go in here, group by group, with the addresses their assembly needs above. */
static const struct pline g0[] = LEFT_OUT;
static const struct pline g1[] = LEFT_OUT;
static const struct pline g720[] = LEFT_OUT;
static const struct pline g2[] = LEFT_OUT;
static const struct pline g3[] = LEFT_OUT;
static const struct pline g3_xml[] = LEFT_OUT;
static const struct pline gMB[] = LEFT_OUT;
static const struct pline gHZK[] = LEFT_OUT;
static const struct pline gHZ[] = LEFT_OUT;
static const struct pline gCS[] = LEFT_OUT;
static const struct pline gNCP[] = LEFT_OUT;
static const struct pline gAR[] = LEFT_OUT;
static const struct pline gSN[] = LEFT_OUT;
static const struct pline gSS[] = LEFT_OUT;
static const struct pline gCFS[] = LEFT_OUT;
static const struct pline gNB[] = LEFT_OUT;
static const struct pline gFC[] = LEFT_OUT;
static const struct pline gGY[] = LEFT_OUT;
static const struct pline g4[] = LEFT_OUT;
static const struct pline g5[] = LEFT_OUT;
static const struct pline gPS[] = LEFT_OUT;
static const struct pline gPAE[] = LEFT_OUT;
static const struct pline gPT[] = LEFT_OUT;
static const struct pline gW21[] = LEFT_OUT;
static const struct pline gW32[] = LEFT_OUT;
static const struct pline gX[] = LEFT_OUT;
static const struct pline gRPV[] = LEFT_OUT;
static const struct pline gL[] = LEFT_OUT;
static const struct pline g40[] = LEFT_OUT;
static const struct pline gV[] = LEFT_OUT;
static const struct pline gD[] = LEFT_OUT;
static const struct pline gGD[] = LEFT_OUT;
static const struct pline gEXD[] = LEFT_OUT;
static const struct pline gDM[] = LEFT_OUT;
static const struct pline gMM[] = LEFT_OUT;
#endif
