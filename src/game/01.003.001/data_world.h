/* GTA VI 01.003.001: weather, rain, water, clock. All addresses are RVAs. */
#ifndef LEONIDA_DATA_WORLD_H
#define LEONIDA_DATA_WORLD_H
#include "shared.h"

#define HAS_WORLD 1

#define WX_TYPES           0xD6B2440u   /* type count, cloud count at +4, type array pointer at +0x38 */
#define WF_CLOCK           0xDC08A20u
#define WF_DAYOFS          0xD6B2700u
#define WF_TARGET          0xD6B2770u
#define WF_HOLD            0xD6B2788u
#define WF_PINNED          0xD6B278Cu
#define WF_ACTIVE          0xD6B2B08u
#define WF_SETS            0xD6B2AF8u
#define WF_FLAGS           0xC2BD318u
#define RF_MOD_MAP         0xD6B2B98u
#define RF_MOD_N           0xD6B2BB8u
#define RF_RAIN_VAR        504u   /* number of the rain level in a weather look, read at 0x7BA88F9 for type +0x0C */
#define WR_CUR             0xD6B2750u   /* struct wr_block */
#define WR_OVER            0xD6B29D8u   /* i32 scripted override type, -1 none: it beats the pin (0x14CBD93) */
#define WR_JE_TAKEN           0x14CBC68u
#define WR_JE_NEXT         0x14CB4DBu
#define WR_SETTYPE         0x14C3AA0u   /* (type, 0) */
#define WR_SETCLOCK        0x5259190u   /* (hour, minute, second) */
#define WR_SCRIPTCS        0xE5D3610u
#define WR_CLOCKCS         0xADD0BE0u
#define WR_SNAP            0xD6B276Cu   /* u8 */
#define WR_CMD             0xD6B2780u
#define WR_FLAGS           0xD6B2784u   /* u16 */
#define WR_RELPEND         0xD6B2786u   /* u8 */
#define WR_BLEND           0xD6B27A8u   /* {from, to} types, f32 at, f32 length, f32 time */

/* Weather fix's season cave: only 01.002.001 has one, here the payload sets the season itself (weather_runtime.h). */
static const struct pline gSE[] = LEFT_OUT;

/* Weather and Time of Day rows (src/asm/weather_req.asm): requests carried out in the per-frame weather update. No
   settings.txt line: world_rows.h puts the hook in while a row needs it. */
static const struct pline gWR[] = {
  {0xe818400, 351, "000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "9c505152565741504151415241535341544531e48b1de601000085db0f84eb000000488d3de7b1dbffe8128c7ef18b0558a3e9fe83fb010f85a20000008b1dc10100003b05bf0100000f8588000000833d1aa3e9feff757f3b1de29fe9fe737744892519a3e9fe44882518a3e9fe48c7052fa3e9feffffffff4c892530a3e9fe44892531a3e9fe448925faa2e9fe89df31f6e809b6caf2891db3a2e9fe891db1a2e9fe891de3a2e9fe448925cca2e9fe4c8925bda2e9fe66c705c4a2e9fe0001c605a5a2e9fe01ffc3891d3d010000ff053f010000eb23ff053b010000eb1bffc03b0525010000750ac70599a2e9feffffffff44892512010000448925ff000000488d3d08b1dbffe8e38a7ef18b1dfd00000085db742c448925f2000000ffcb488d3db9865bfce8148b7ef189df31f631d2e8590ca4f6488d3da2865bfce8ad8a7ef1415c5b415b415a415941585f5e5a59589d0f840e37cbf2e97c2fcbf2"},
  {0x14cb4d5, 6, "0f848d070000", "e926cf340d90"},
};
#endif
